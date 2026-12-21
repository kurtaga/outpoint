#include "tiles3d/TilesPlugin.hpp"

#include <cmath>
#include <memory>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <Cesium3DTiles/BoundingVolume.h>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesSelection/TileContent.h>
#include <Cesium3DTilesSelection/Tileset.h>
#include <Cesium3DTilesSelection/TilesetExternals.h>
#include <Cesium3DTilesSelection/TilesetLoadFailureDetails.h>
#include <Cesium3DTilesSelection/TilesetOptions.h>
#include <Cesium3DTilesSelection/ViewState.h>
#include <CesiumAsync/AsyncSystem.h>
#include <CesiumAsync/GunzipAssetAccessor.h>
#include <CesiumAsync/IAssetAccessor.h>
#include <CesiumGltfConverters/registerAllConverterTypes.h>
#if defined(__EMSCRIPTEN__)
#include "tiles3d/detail/FetchAssetAccessor.hpp"
#else // !__EMSCRIPTEN__
#include <CesiumCurl/CurlAssetAccessor.h>
#endif // __EMSCRIPTEN__
#include <CesiumGeometry/OrientedBoundingBox.h>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "core/ThreadPool.hpp"
#include "core/Time.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/FramePlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/Type.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/WindowPlugin.hpp"

#include "tiles3d/detail/FileSystemAssetAccessor.hpp"
#include "tiles3d/detail/ResourcePreparer.hpp"
#include "tiles3d/detail/TaskProcessor.hpp"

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

	std::unordered_map<entt::entity, Cesium3DTilesSelection::TilesetViewGroup>
		viewGroups;
};

std::optional<Cesium3DTilesSelection::ViewState> to_view_state(
	const engine::Camera& camera,
	const engine::PerspectiveProjection& projection,
	const engine::WorldTransform& worldTransform)
{
	std::optional<float> aspectRatio = camera.pixelViewport.aspectRatio();

	if (!aspectRatio)
	{
		return std::nullopt;
	}

	const double width = camera.pixelViewport.width;
	const double height = camera.pixelViewport.height;

	const glm::dmat3 rotation = glm::dmat3(worldTransform.localToWorld);
	const double horizontalFov = 2.0 *
		std::atan(std::tan(projection.verticalFov * 0.5) * (*aspectRatio));

	return Cesium3DTilesSelection::ViewState{
		glm::dvec3(worldTransform.localToWorld[3]), // position
		glm::normalize(-glm::dvec3(rotation[2])),   // direction
		glm::normalize(glm::dvec3(rotation[1])),    // up
		glm::dvec2(width, height),
		horizontalFov,
		projection.verticalFov,
	};
}

std::unordered_map<entt::entity, std::vector<Cesium3DTilesSelection::ViewState>>
gather_visibility_group_view_states(entt::registry& registry)
{
	std::unordered_map<entt::entity,
		std::vector<Cesium3DTilesSelection::ViewState>>
		groupViewStates;

	for (const entt::entity groupEntity :
		registry.view<engine::VisibilityGroup>())
	{
		const auto* cameras =
			registry
				.try_get<engine::InverseRelation<engine::InVisibilityGroup>>(
					groupEntity);
		if (!cameras)
		{
			continue; // no cameras observe this group
		}

		for (const entt::entity cameraEntity : cameras->sources)
		{
			const auto* camera = registry.try_get<engine::Camera>(cameraEntity);
			const auto* projection =
				registry.try_get<engine::PerspectiveProjection>(cameraEntity);
			const auto* worldTransform =
				registry.try_get<engine::WorldTransform>(cameraEntity);
			if (!registry.all_of<engine::ActiveCamera>(cameraEntity) ||
				!camera || !projection || !worldTransform)
			{
				continue;
			}

			if (const auto viewState =
					to_view_state(*camera, *projection, *worldTransform))
			{
				groupViewStates[groupEntity].push_back(*viewState);
			}
		}
	}

	return groupViewStates;
}

void update_tilesets(entt::registry& registry)
{
	registry.ctx()
		.get<CesiumTilesetServices>()
		.asyncSystem.dispatchMainThreadTasks();

	const auto groupViewStates = gather_visibility_group_view_states(registry);
	if (groupViewStates.empty())
	{
		return; // nothing observing the tilesets
	}

	const float deltaSec =
		static_cast<float>(registry.ctx().get<core::Time>().deltaSec());

	for (auto [entity, settings, cesiumTileset] :
		registry.view<Tileset, CesiumTileset>().each())
	{
		Cesium3DTilesSelection::Tileset& tileset = *cesiumTileset.tileset;

		// Allow changes to maximum screen space error.
		tileset.getOptions().maximumScreenSpaceError =
			settings.maximumScreenSpaceError;

		for (const auto& [groupEntity, viewStates] : groupViewStates)
		{
			Cesium3DTilesSelection::TilesetViewGroup& viewGroup =
				cesiumTileset.viewGroups[groupEntity]; // [] creates lazily

			const auto& result =
				tileset.updateViewGroup(viewGroup, viewStates, deltaSec);

			const engine::RenderLayers groupLayers =
				engine::visibility::layers_of(registry, groupEntity);

			engine::VisibleEntities& visibleEntities =
				registry.get_or_emplace<engine::VisibleEntities>(groupEntity);

			const auto add_to_visible_entities =
				[&](const Cesium3DTilesSelection::Tile& tile, bool fadingIn)
			{
				if (tile.getState() !=
					Cesium3DTilesSelection::TileLoadState::Done)
				{
					return; // ResourcePreparer::prepareInMainThread not done
					        // yet
				}

				const auto* renderContent =
					tile.getContent().getRenderContent();
				if (!renderContent)
				{
					return; // contentless tile
				}

				const auto* spawned = static_cast<const SpawnedTile*>(
					renderContent->getRenderResources());

				OP_CHECK(spawned &&
					"ResourcePreparer::prepareInMainThread"
					" didn't return SpawnedTile for some reason");

				const float percentage =
					renderContent->getLodTransitionFadePercentage();

				registry.get<Tile>(spawned->tileEntity).opacity =
					!tileset.getOptions().enableLodTransitionPeriod
					? 1.0f
					: (fadingIn ? percentage : 1.0f - percentage);

				for (const entt::entity primitive : spawned->primitiveEntities)
				{
					if (groupLayers.anyOf(
							engine::visibility::layers_of(registry, primitive)))
					{
						visibleEntities
							.entities[registry
									.get<engine::VisibilityClass>(primitive)
									.id]
							.push_back(primitive);
					}
				}
			};

			for (const auto& tile : result.tilesToRenderThisFrame)
			{
				add_to_visible_entities(*tile, /*fadingIn=*/true);
			}

			// TODO: research cesium-native LOD transition more.
			if (tileset.getOptions().enableLodTransitionPeriod)
			{
				for (const auto& tile : result.tilesFadingOut)
				{
					add_to_visible_entities(*tile, /*fadingIn=*/false);
				}
			}
		}

		tileset.loadTiles();

		// Drop Cesium ViewGroup whose VisibilityGroup is gone.
		std::erase_if(cesiumTileset.viewGroups,
			[&](const auto& entry)
			{
				const entt::entity groupEntity = entry.first;
				return !registry.valid(groupEntity);
			});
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
		.asyncSystem = services.asyncSystem,
	};

	Cesium3DTilesSelection::TilesetOptions options{
		.maximumScreenSpaceError = tileset.maximumScreenSpaceError,
		.enableFogCulling = false,
		.maximumCachedBytes = tileset.maximumCachedBytes,
		.enableLodTransitionPeriod = tileset.enableLodTransitionPeriod,
		.lodTransitionLength = tileset.lodTransitionLength,
	};

	// The tileset failed to load.
	options.loadErrorCallback =
		[](const Cesium3DTilesSelection::TilesetLoadFailureDetails& details)
	{
		OP_LOG_ERROR("tileset failed to load (status {}): {}",
			details.statusCode, details.message);
	};

	auto cesiumTileset = std::visit(
		[&]<typename Source>(const Source& source)
			-> std::unique_ptr<Cesium3DTilesSelection::Tileset>
		{
			if constexpr (std::is_same_v<Source, CesiumIon>)
			{
				OP_LOG_INFO(
					"Creating tileset from ion asset {}", source.assetId);

				return std::make_unique<Cesium3DTilesSelection::Tileset>(
					externals, source.assetId, source.accessToken, options,
					std::string{CesiumIon::API_URL});
			}
			else
			{
				OP_LOG_INFO("Creating tileset from uri {}", source);

				return std::make_unique<Cesium3DTilesSelection::Tileset>(
					externals, source, options);
			}
		},
		tileset.source);

	registry.emplace<CesiumTileset>(
		entity, CesiumTileset{.tileset = std::move(cesiumTileset)});

	registry.get<CesiumTileset>(entity)
		.tileset->getRootTileAvailableEvent()
		.thenInMainThread(
			[&registry, entity]()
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
					Cesium3DTiles::getOrientedBoundingBoxFromBoundingVolume(
						root->getBoundingVolume());

				registry.ctx().get<entt::dispatcher>().trigger(
					RootTileLoadedEvent{
						.tileset = entity,
						.obb =
							math::Obb<double>{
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
	CesiumGltfConverters::registerAllConverterTypes();

	entt::registry& registry = engine.registry<engine::Main>();

	auto& threadPool = registry.ctx().get<core::ThreadPool>();
	auto& fileSystem = registry.ctx().get<core::FileSystem>();

	fileSystem.mount("tiles3d", "/home/kurta/tilesets");

	// HTTP transport: libcurl natively, Emscripten Fetch on the web.
#if defined(__EMSCRIPTEN__)
	auto httpAccessor = std::make_shared<FetchAssetAccessor>();
#else  // !__EMSCRIPTEN__
	auto httpAccessor = std::make_shared<CesiumCurl::CurlAssetAccessor>();
#endif // __EMSCRIPTEN__

	registry.ctx().emplace<CesiumTilesetServices>(CesiumTilesetServices{
		.asyncSystem = CesiumAsync::AsyncSystem(
			std::make_shared<TaskProcessor>(threadPool)),
		// TODO: understand gunzip accessor.
		.assetAccessor = std::make_shared<CesiumAsync::GunzipAssetAccessor>(
			std::make_shared<FileSystemAssetAccessor>(
				httpAccessor, fileSystem)),
	});

	OP_ADD_SYSTEM(engine::Main, engine::PostUpdate, update_tilesets)
		.in<engine::VisibilitySet>();
}

} // namespace tiles3d
