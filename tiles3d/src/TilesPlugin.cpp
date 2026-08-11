#include "tiles3d/TilesPlugin.hpp"

#include <cmath>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <Cesium3DTilesContent/registerAllTileContentTypes.h>
#include <Cesium3DTilesSelection/BoundingVolume.h>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesSelection/TileContent.h>
#include <Cesium3DTilesSelection/Tileset.h>
#include <Cesium3DTilesSelection/TilesetExternals.h>
#include <Cesium3DTilesSelection/TilesetOptions.h>
#include <Cesium3DTilesSelection/ViewState.h>
#include <CesiumAsync/AsyncSystem.h>
#include <CesiumAsync/GunzipAssetAccessor.h>
#include <CesiumAsync/IAssetAccessor.h>
#include <CesiumCurl/CurlAssetAccessor.h>
#include <CesiumGeometry/OrientedBoundingBox.h>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "core/ThreadPool.hpp"
#include "core/Time.hpp"
#include "engine/Type.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/FramePlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/VisibleObjectPlugin.hpp"
#include "engine/WindowPlugin.hpp"

#include "tiles3d/detail/ResourcePreparer.hpp"
#include "tiles3d/detail/TaskProcessor.hpp"
#include "tiles3d/detail/FileSystemAssetAccessor.hpp"

namespace tiles3d
{

namespace // anonymous
{

struct CesiumTilesetServices
{
	CesiumAsync::AsyncSystem asyncSystem;
	std::shared_ptr<CesiumAsync::IAssetAccessor> assetAccessor;
};

struct CesiumTileset
{
	std::unique_ptr<Cesium3DTilesSelection::Tileset> tileset;
};

std::optional<Cesium3DTilesSelection::ViewState> to_view_state(
	entt::registry& registry, const engine::PerspectiveProjection& projection,
	const engine::WorldTransform& worldTransform,
	const engine::Relation<engine::RendersTo>& rendersTo)
{
	const engine::Window* window =
		registry.try_get<engine::Window>(rendersTo.target);
	if (!window)
	{
		return std::nullopt; // skip, not rendering to any window
	}

	const double width = window->platform.width();
	const double height = window->platform.height();
	if (width <= 0.0 || height <= 0.0)
	{
		return std::nullopt; // skip, window most likely minimized
	}

	const glm::dmat3 rotation = glm::dmat3(worldTransform.localToWorld);
	const double horizontalFov = 2.0 *
		std::atan(std::tan(projection.verticalFov * 0.5) * (width / height));

	return Cesium3DTilesSelection::ViewState{
		glm::dvec3(worldTransform.localToWorld[3]), // position
		-glm::dvec3(rotation[2]), // direction
		glm::dvec3(rotation[1]), // up
		glm::dvec2(width, height),
		horizontalFov,
		projection.verticalFov
	};
}

void update_tilesets(entt::registry& registry)
{
	registry.ctx().get<CesiumTilesetServices>().asyncSystem.dispatchMainThreadTasks();

	// TODO: possibly make each view its own view group.
	// However this has some trade offs, has to be researched more.

	// TODO: as Tilesets can have their own LocalTrnsform we should
	// not gather all view states, but manage them separately.
	// Gather all view states from all cameras.
	std::vector<Cesium3DTilesSelection::ViewState> allViewStates;
	for (const auto [cameraEntity, projection, worldTransform, rendersTo] :
		registry.view<engine::ActiveCamera, engine::PerspectiveProjection,
			engine::WorldTransform, engine::Relation<engine::RendersTo>>()
				.each())
	{
		if (const std::optional<Cesium3DTilesSelection::ViewState> viewState =
			to_view_state(registry, projection, worldTransform, rendersTo))
		{
			allViewStates.push_back(*viewState);
		}
	}

	if (allViewStates.empty())
	{
		// No view states to update the tilesets with.
		return;
	}

	const float deltaSec =
		static_cast<float>(registry.ctx().get<core::Time>().deltaSec());

	std::vector<entt::entity> allVisibleEntities; // from all view states
	// Transition per visible object, applied to every camera's VisibleObjects.
	// Cesium fades per tile (one default view group), so it is view-independent.
	entt::dense_map<entt::entity, engine::VisibilityTransition> transitions;
	for (const auto [entity, cesiumTileset] :
		registry.view<CesiumTileset>().each())
	{
		Cesium3DTilesSelection::Tileset& tileset = *cesiumTileset.tileset;

		// Cull at once with all view states.
		const auto& result = tileset.updateViewGroup(
			tileset.getDefaultViewGroup(), allViewStates, deltaSec);

		tileset.loadTiles();

		const auto add_to_all_visible_entities =
			[&](const Cesium3DTilesSelection::Tile& tile, bool fadingIn)
		{
			if (tile.getState() != Cesium3DTilesSelection::TileLoadState::Done)
			{
				return; // ResourcePreparer::prepareInMainThread not done yet
			}

			const auto* renderContent = tile.getContent().getRenderContent();
			if (!renderContent)
			{
				return; // contentless tile
			}

			const auto* spawned = static_cast<const SpawnedTile*>(
				renderContent->getRenderResources());

			OP_CHECK(spawned && "ResourcePreparer::prepareInMainThread"
				   " didn't return SpawnedTile for some reason");

			// Defaults to engine::VisibilityTransitionState::None.
			engine::VisibilityTransition transition;
			if (tileset.getOptions().enableLodTransitionPeriod)
			{
				transition.state = fadingIn
					? engine::VisibilityTransitionState::In
					: engine::VisibilityTransitionState::Out;
				transition.percentage =
					renderContent->getLodTransitionFadePercentage();
			}

			for (const entt::entity primitive : spawned->primitiveEntities)
			{
				allVisibleEntities.push_back(primitive);
				transitions[primitive] = transition;
			}
		};

		for (const auto& tile : result.tilesToRenderThisFrame)
		{
			add_to_all_visible_entities(*tile, /*fadingIn=*/true);
		}

		// TODO: research cesium-native LOD transition more.
		if (tileset.getOptions().enableLodTransitionPeriod)
		{
			for (const auto& tile : result.tilesFadingOut)
			{
				add_to_all_visible_entities(*tile, /*fadingIn=*/false);
			}
		}
	}

	// Actually populate per-camera VisibleEntities.
	for (const entt::entity cameraEntity :
		registry.view<engine::ActiveCamera>())
	{
		engine::VisibleEntities& visible =
			registry.get_or_emplace<engine::VisibleEntities>(cameraEntity);
		engine::VisibleObjects& visibleObjects =
			registry.get_or_emplace<engine::VisibleObjects>(cameraEntity);

		for (const entt::entity visibleEntity : allVisibleEntities)
		{
			if (engine::visibility::layers_of(registry, cameraEntity).anyOf(
				engine::visibility::layers_of(registry, visibleEntity)))
			{
				// FIXME: expects VisibilityClass to be present on the entity.
				// Think about if we should try_get instead.
				visible.entities[
					registry.get<engine::VisibilityClass>(visibleEntity).id]
					.push_back(visibleEntity);

				visibleObjects.byEntity[visibleEntity] = engine::VisibleObject{
					.transition = transitions[visibleEntity] };
			}
		}
	}
}

} // anonymous namespace

void Tileset::on_construct(entt::registry& registry, const entt::entity entity)
{
	const auto& tileset = registry.get<Tileset>(entity);
	auto& services = registry.ctx().get<CesiumTilesetServices>();

	Cesium3DTilesSelection::TilesetExternals externals{
		.pAssetAccessor = services.assetAccessor,
		.pPrepareRendererResources =
			std::make_shared<ResourcePreparer>(registry, entity),
		.asyncSystem = services.asyncSystem
	};

	Cesium3DTilesSelection::TilesetOptions options{
		.maximumScreenSpaceError = tileset.maximumScreenSpaceError,
		.forbidHoles = true,
		.enableFogCulling = false,
		.maximumCachedBytes = tileset.maximumCachedBytes,
		.enableLodTransitionPeriod = tileset.enableLodTransitionPeriod,
		.lodTransitionLength = tileset.lodTransitionLength,
	};

	auto cesiumTileset = std::visit(
		[&]<typename Source>(const Source& source)
			-> std::unique_ptr<Cesium3DTilesSelection::Tileset>
		{
			if constexpr (std::is_same_v<Source, CesiumIon>)
			{
				OP_LOG_INFO("Creating tileset from ion asset {}",
					source.assetId);

				return std::make_unique<Cesium3DTilesSelection::Tileset>(
					externals, source.assetId, source.accessToken,
					options, std::string{ CesiumIon::API_URL });
			}
			else
			{
				OP_LOG_INFO("Creating tileset from uri {}", source);

				return std::make_unique<Cesium3DTilesSelection::Tileset>(
					externals, source, options);
			}
		},
		tileset.source);

	registry.emplace<CesiumTileset>(entity,
		CesiumTileset{ .tileset = std::move(cesiumTileset) });

	registry.get<CesiumTileset>(entity).tileset->getRootTileAvailableEvent()
		.thenInMainThread([&registry, entity]()
			{
				if (!registry.valid(entity))
				{
					return; // tileset entity destroyed while loading
				}

				const Cesium3DTilesSelection::Tile* root =
					registry.get<CesiumTileset>(entity).tileset->getRootTile();

				OP_CHECK(root && "Tileset root failed to load");

				// Generalize whichever volume kind the JSON used
				// to an OBB.
				const CesiumGeometry::OrientedBoundingBox obb =
					Cesium3DTilesSelection::
						getOrientedBoundingBoxFromBoundingVolume(
							root->getBoundingVolume());

				registry.ctx().get<entt::dispatcher>()
					.trigger(RootTileLoadedEvent{
						.tileset = entity,
						.obb = math::Obb<double>{
							.center = obb.getCenter(),
							.halfAxesBasis = obb.getHalfAxes(),
						},
					});
			});
}

void TilesPlugin::require(engine::Engine& engine)
{
	OP_REQUIRE_PLUGIN(TilesPlugin, engine::ThreadPoolPlugin);
	OP_REQUIRE_PLUGIN(TilesPlugin, engine::FileSystemPlugin);
	OP_REQUIRE_PLUGIN(TilesPlugin, engine::FramePlugin);
	OP_REQUIRE_PLUGIN(TilesPlugin, engine::VisibleObjectPlugin);
	// TODO: optionally depend on point cloud and gaussian splat plugin.
	// Change behaviour based on if they are present.
	// It is a run-time, not a compile-time dependency.
	OP_REQUIRE_PLUGIN(TilesPlugin, engine::PointCloudPlugin);
}

void TilesPlugin::build(engine::Engine& engine)
{
	// NOTE: this must be called before loading any tilesets.
	// It registers Cesium's tile-content decoders (pnts, b3dm,
	// i3dm, glb).
	Cesium3DTilesContent::registerAllTileContentTypes();

	entt::registry& registry = engine.registry<engine::Main>();

	auto& threadPool = registry.ctx().get<core::ThreadPool>();
	auto& fileSystem = registry.ctx().get<core::FileSystem>();

	fileSystem.mount("tiles3d", "/home/kurta/tilesets");

	registry.ctx().emplace<CesiumTilesetServices>(
		CesiumTilesetServices{
			.asyncSystem = CesiumAsync::AsyncSystem(
				std::make_shared<TaskProcessor>(threadPool)),
			// TODO: understand gunzip accessor.
			.assetAccessor = std::make_shared<CesiumAsync::GunzipAssetAccessor>(
				std::make_shared<FileSystemAssetAccessor>(
					std::make_shared<CesiumCurl::CurlAssetAccessor>(),
					fileSystem))
		});

	OP_ADD_SYSTEM(engine::Main, engine::PostUpdate, update_tilesets)
		.in<engine::VisibilitySet>();
}

} // namespace tiles3d