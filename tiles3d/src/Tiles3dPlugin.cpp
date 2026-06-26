#include "tiles3d/Tiles3dPlugin.hpp"

#include <cmath>
#include <optional>
#include <span>
#include <type_traits>
#include <variant>
#include <vector>

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "core/ThreadPool.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"

#include "tiles3d/Tileset.hpp"
#include "tiles3d/detail/TilesetStream.hpp"

namespace tiles3d
{

// Live tileset state, owned by the entity carrying TilesetSource. Holds the
// cesium stream (behind its pimpl) and the map from cesium tiles to the engine
// entities they spawned, so unloads can despawn them.
struct Tileset
{
	static constexpr bool in_place_delete = true;

	detail::TilesetStream stream;
	entt::dense_map<detail::TileId, std::vector<entt::entity>> tileEntities;
};

namespace // anonymous
{

void create_tileset(entt::registry& registry, entt::entity entity)
{
	auto& source = registry.get<TilesetSource>(entity);
	auto& threadPool = registry.ctx().get<core::ThreadPool>();

	registry.emplace<Tileset>(entity,
		Tileset{ .stream = detail::TilesetStream(threadPool, source) });
}

std::optional<detail::TilesetViewState> build_view_state(
	entt::registry& main, entt::entity camEntity)
{
	auto* projection = main.try_get<engine::PerspectiveProjection>(camEntity);
	auto* globalTransform = main.try_get<engine::GlobalTransform>(camEntity);
	auto* rendersTo =
		main.try_get<engine::Relation<engine::RendersTo>>(camEntity);
	if (!projection || !globalTransform || !rendersTo) return std::nullopt;

	auto* window = main.try_get<engine::Window>(rendersTo->target);
	if (!window) return std::nullopt;

	uint32_t width = window->instance.width();
	uint32_t height = window->instance.height();
	if (width == 0 || height == 0) return std::nullopt;

	glm::dvec3 position = glm::dvec3(globalTransform->matrix[3]);
	glm::dvec3 forward = -glm::normalize(glm::dvec3(globalTransform->matrix[2]));
	glm::dvec3 up = glm::normalize(glm::dvec3(globalTransform->matrix[1]));

	double verticalFov = static_cast<double>(projection->verticalFov);
	double aspect = static_cast<double>(width) / static_cast<double>(height);
	double horizontalFov = 2.0 * std::atan(std::tan(verticalFov * 0.5) * aspect);

	return detail::TilesetViewState{
		.position = position,
		.direction = forward,
		.up = up,
		.viewportSize = glm::dvec2(width, height),
		.horizontalFov = horizontalFov,
		.verticalFov = verticalFov
	};
}

// Pumps cesium, selects tiles per camera, and fires the root-loaded event.
void update_tilesets(entt::registry& main)
{
	auto& dispatcher = main.ctx().get<entt::dispatcher>();

	auto cameras = main.view<engine::ActiveCamera, engine::PerspectiveProjection,
		engine::GlobalTransform, engine::Relation<engine::RendersTo>>();

	for (auto [entity, tileset] : main.view<Tileset>().each())
	{
		// Cesium 0.59+ no longer dispatches main-thread tasks inside loadTiles /
		// updateViewGroup; pump it ourselves or downloaded tiles never finalize.
		tileset.stream.dispatchMainThreadTasks();

		if (tileset.stream.tick())
		{
			dispatcher.enqueue<TilesetRootLoaded>(TilesetRootLoaded{
				.entity = entity,
				.center = tileset.stream.rootCenter(),
				.radius = tileset.stream.rootRadius()
			});
		}

		// One cesium view group per camera (group key = camera entity).
		for (entt::entity camEntity : cameras)
		{
			auto view = build_view_state(main, camEntity);
			if (!view) continue;

			tileset.stream.update(camEntity,
				std::span<const detail::TilesetViewState>(&*view, 1));
		}

		tileset.stream.loadTiles();
	}

	dispatcher.update<TilesetRootLoaded>();
	dispatcher.update<TilesetLoadFailed>();
}

// Turns cesium load/unload deltas into engine entities. A loaded tile becomes an
// ordinary point-cloud entity (Transform + Object + Points); the engine uploads
// and renders it. An unloaded tile destroys its entities (sync_entities then
// reaps the render counterparts + their PointsBuffer).
void apply_tile_lifecycle(entt::registry& main)
{
	for (auto [entity, tileset] : main.view<Tileset>().each())
	{
		glm::dmat4 tilesetWorld{ 1.0 };
		if (auto* gt = main.try_get<engine::GlobalTransform>(entity))
		{
			tilesetWorld = gt->matrix;
		}

		for (auto& loaded : tileset.stream.drainLoaded())
		{
			auto& entities = tileset.tileEntities[loaded.id];

			for (auto& primitive : loaded.primitives)
			{
				std::visit([&](auto& data)
				{
					using T = std::decay_t<decltype(data)>;

					if constexpr (std::is_same_v<T, std::vector<engine::Point>>)
					{
						if (data.empty()) return;

						const entt::entity tile = main.create();

						main.emplace<engine::Transform>(tile, engine::Transform{
							tilesetWorld * primitive.localToTilesetMatrix });
						main.emplace<engine::Object>(tile);
						main.emplace<engine::Points>(tile,
							engine::Points{ std::move(data) });

						entities.push_back(tile);
					}
				}, primitive.content);
			}
		}

		for (auto& unloaded : tileset.stream.drainUnloaded())
		{
			auto it = tileset.tileEntities.find(unloaded.id);
			if (it == tileset.tileEntities.end()) continue;

			for (entt::entity tile : it->second)
			{
				if (main.valid(tile)) main.destroy(tile);
			}

			tileset.tileEntities.erase(it);
		}
	}
}

// Writes cesium's per-camera selection into the shared visible set under the
// point-cloud class id (tiles deliberately lack VisibilityClass, so the engine's
// frustum culler ignores them — cesium's SSE selection is authoritative).
void select_tiles(entt::registry& main)
{
	const entt::id_type pointCloudClass =
		entt::type_hash<engine::PointCloud>::value();

	for (auto [tsEntity, tileset] : main.view<Tileset>().each())
	{
		for (entt::entity camEntity : main.view<engine::ActiveCamera>())
		{
			const std::vector<detail::TileId> selected =
				tileset.stream.selected(camEntity);
			if (selected.empty()) continue;

			auto& visible =
				main.get_or_emplace<engine::VisibleEntities>(camEntity);
			auto& list = visible.entities[pointCloudClass];

			for (detail::TileId id : selected)
			{
				auto it = tileset.tileEntities.find(id);
				if (it == tileset.tileEntities.end()) continue;

				for (entt::entity tile : it->second)
				{
					list.push_back(tile);
				}
			}
		}
	}
}

} // anonymous namespace

void Tiles3dPlugin::require(engine::Engine& engine)
{
	OP_CHECK(engine.hasPlugin<engine::ThreadPoolPlugin>() &&
		"Tiles3dPlugin requires ThreadPoolPlugin");
	OP_CHECK(engine.hasPlugin<engine::PointCloudPlugin>() &&
		"Tiles3dPlugin requires PointCloudPlugin");
}

void Tiles3dPlugin::build(engine::Engine& engine)
{
	engine.registry<engine::Main>().on_construct<TilesetSource>()
		.connect<&create_tileset>();

	engine.addSystem<engine::Main, engine::Update>(update_tilesets);
	engine.addSystem<engine::Main, engine::Update>(apply_tile_lifecycle);
	engine.addSystem<engine::Main, engine::PostUpdate>(select_tiles);
}

} // namespace tiles3d
