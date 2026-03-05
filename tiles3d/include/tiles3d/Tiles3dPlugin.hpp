#pragma once

#include <cmath>
#include <string>

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "tiles3d/detail/Tileset.hpp"

namespace tiles3d
{

struct Tileset3d
{
	static constexpr bool in_place_delete = true;

	Tileset instance;
};

struct Tileset3dDesc
{
	// Load by URI (direct tileset.json URL).
	std::string uri;

	// If uri not set, load from Cesium ion.
	std::optional<IonSource> ion;

	double maxScreenSpaceError = 16.0;
	uint32_t maxSimultaneousLoads = 8;

	static void on_construct(entt::registry& registry, entt::entity entity)
	{
		auto& desc = registry.get<Tileset3dDesc>(entity);

		auto& context = registry.ctx().get<TilesetContext>();

		registry.emplace<Tileset3d>(entity, Tileset3d{
				.instance = Tileset(context, TilesetDesc{
					.uri = desc.uri,
					.ion = desc.ion,
					.maxScreenSpaceError = desc.maxScreenSpaceError,
					.maxSimultaneousLoads = desc.maxSimultaneousLoads
				})
			});
	}
};

struct Tileset3dLoadEvent
{
	entt::entity entity = entt::null;

	glm::dvec3 center{ 0.0 };
};

struct Tileset3dFailEvent
{
	entt::entity entity = entt::null;

	std::string error;
};

namespace // anonymous
{

std::optional<TilesetViewState> build_view_state(
	entt::registry& main, entt::entity camEntity)
{
	auto* projection =
		main.try_get<engine::PerspectiveProjection>(camEntity);
	auto* globalTransform =
		main.try_get<engine::GlobalTransform>(camEntity);
	auto* rendersTo =
		main.try_get<engine::Relation<engine::RendersTo>>(camEntity);
	if (!projection || !globalTransform || !rendersTo) return std::nullopt;

	auto* window = main.try_get<engine::Window>(rendersTo->target);
	if (!window) return std::nullopt;

	uint32_t width = window->instance.width();
	uint32_t height = window->instance.height();
	if (width == 0 || height == 0) return std::nullopt;

	glm::dvec3 position = glm::dvec3(globalTransform->matrix[3]);

	glm::dvec3 forward = -glm::normalize(glm::dvec3(
		globalTransform->matrix[2]));
	glm::dvec3 up = glm::normalize(glm::dvec3(
		globalTransform->matrix[1]));

	double verticalFov = static_cast<double>(projection->verticalFov);
	double aspect = static_cast<double>(width) /
		static_cast<double>(height);
	double horizontalFov = 2.0 * std::atan(
		std::tan(verticalFov * 0.5) * aspect);

	return TilesetViewState{
		.position = position,
		.direction = forward,
		.up = up,
		.viewportSize = glm::dvec2(width, height),
		.horizontalFov = horizontalFov,
		.verticalFov = verticalFov
	};
}

void update_tilesets(entt::registry& main)
{
	auto& dispatcher = main.ctx().get<entt::dispatcher>();

	// Group cameras by ViewGroup.
	// Cameras with Relation<InViewGroup> → group by target entity.
	// Cameras without → each is its own group (keyed by camera entity).
	entt::dense_map<entt::entity,
		std::vector<TilesetViewState>> groups;

	auto cameras = main.view<engine::ActiveCamera,
		engine::PerspectiveProjection, engine::GlobalTransform,
		engine::Relation<engine::RendersTo>>();

	for (auto [camEntity, projection, globalTransform, rendersTo] :
		cameras.each())
	{
		auto viewState = build_view_state(main, camEntity);
		if (!viewState) continue;

		auto* inGroup = main.try_get<
			engine::Relation<engine::InViewGroup>>(camEntity);
		entt::entity groupEntity = inGroup
			? inGroup->target : camEntity;

		groups[groupEntity].push_back(*viewState);
	}

	// Update each tileset.
	auto tilesets = main.view<Tileset3d, engine::GlobalTransform>();

	for (auto [entity, tileset3d, globalTransform] : tilesets.each())
	{
		// 1. Process async responses + completed tile loads.
		//    loadTiles dispatches main-thread tasks, making
		//    downloaded tiles available for selection below.
		bool rootJustLoaded = tileset3d.instance.tick();
		tileset3d.instance.loadTiles();

		if (rootJustLoaded)
		{
			dispatcher.enqueue<Tileset3dLoadEvent>(Tileset3dLoadEvent{
				.entity = entity,
				.center = tileset3d.instance.rootCenter()
			});
		}

		// 2. Select tiles per group.
		for (const auto& [groupEntity, viewStates] : groups)
		{
			tileset3d.instance.updateGroup(groupEntity, viewStates);
		}

		// 3. Kick off loading for newly-requested tiles.
		tileset3d.instance.loadTiles();
	}

	dispatcher.update<Tileset3dLoadEvent>();
	dispatcher.update<Tileset3dFailEvent>();
}

void extract_tilesets(entt::registry& render, entt::registry*& main)
{
	// Build group → [render camera entities] from main world.
	entt::dense_map<entt::entity,
		std::vector<entt::entity>> groupCameras;

	auto cameras = main->view<engine::ActiveCamera,
		engine::Relation<engine::RendersTo>>();

	for (auto [camEntity, rendersTo] : cameras.each())
	{
		auto* synced =
			main->try_get<engine::SyncedTo<engine::Render>>(camEntity);
		if (!synced) continue;

		auto* inGroup = main->try_get<
			engine::Relation<engine::InViewGroup>>(camEntity);
		entt::entity group = inGroup
			? inGroup->target : camEntity;

		groupCameras[group].push_back(synced->entity);
	}

	auto tilesets = main->view<Tileset3d, engine::GlobalTransform>();

	for (auto [entity, tileset3d, globalTransform] : tilesets.each())
	{
		for (const auto& [group, renderCams] : groupCameras)
		{
			for (const auto& tile :
				tileset3d.instance.collectVisibleTiles(group))
			{
				glm::dmat4 worldMatrix = globalTransform.matrix *
					tile.localTransform;

				auto renderEntity = render.create();
				render.emplace<engine::Temporary>(renderEntity);
				render.emplace<engine::ExtractedPointCloud>(renderEntity,
					engine::ExtractedPointCloud{
						.points = tile.points,
						.count = tile.count,
						.pointSpacingMeters = tile.pointSpacingMeters,
						.localToWorldMatrix = worldMatrix
					});

				for (auto cam : renderCams)
				{
					auto& visible = render.get_or_emplace<
						engine::RenderVisibleEntities>(cam);
					visible.entities[engine::PointCloudClass]
						.push_back(renderEntity);
				}
			}
		}
	}
}

} // anonymous namespace

struct Tiles3dPlugin
{
	void require(engine::Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<engine::PointCloudPlugin>() &&
			"Tiles3dPlugin requires PointCloudPlugin");
	}

	void build(engine::Engine& engine)
	{
		engine.addSystem<engine::Main, engine::Update, &update_tilesets>();

		engine.addSystem<engine::Render, engine::Extract,
			&extract_tilesets>();
	}

	void finish(engine::Engine& engine)
	{
		auto& mainRegistry = engine.registry<engine::Main>();
		auto& renderRegistry = engine.registry<engine::Render>();

		auto& device = renderRegistry.ctx().get<renderer::Device>();
		auto& threadPool = mainRegistry.ctx().get<core::ThreadPool>();

		mainRegistry.ctx().emplace<TilesetContext>(device, threadPool);
	}
};

} // namespace tiles3d
