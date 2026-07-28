#include "tiles3d/TilesPlugin.hpp"

#include <cmath>
#include <memory>
#include <optional>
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

#include "core/Log.hpp"
#include "core/ThreadPool.hpp"
#include "core/Time.hpp"
#include "engine/Type.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/TimePlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/WindowPlugin.hpp"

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
};

std::optional<Cesium3DTilesSelection::ViewState> to_view_state(
	entt::registry& registry, const engine::PerspectiveProjection& projection,
	const engine::GlobalTransform& transform,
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

	const glm::dmat3 rotation = glm::dmat3(transform.matrix);
	const double horizontalFov = 2.0 *
		std::atan(std::tan(projection.verticalFov * 0.5) * (width / height));

	return Cesium3DTilesSelection::ViewState{
		glm::dvec3(transform.matrix[3]), // position
		-glm::dvec3(rotation[2]), // direction
		glm::dvec3(rotation[1]), // up
		glm::dvec2(width, height),
		horizontalFov,
		projection.verticalFov
	};
}

void add_tileset_bounds(entt::registry& registry)
{
	auto& dispatcher = registry.ctx().get<entt::dispatcher>();

	for (const auto [entity, cesiumTileset] :
		registry.view<CesiumTileset>(entt::exclude<TilesetBounds>).each())
	{
		const Cesium3DTilesSelection::Tile* root =
			cesiumTileset.tileset->getRootTile();
		if (!root)
		{
			continue; // JSON not parsed yet
		}

		const CesiumGeometry::BoundingSphere sphere =
			Cesium3DTilesSelection::getOrientedBoundingBoxFromBoundingVolume(
				root->getBoundingVolume()).toSphere();

		registry.emplace<TilesetBounds>(entity,
			TilesetBounds{
				.center = sphere.getCenter(),
				.radius = sphere.getRadius(),
			});

		// Enqueue now.
		dispatcher.enqueue<TilesetLoadedEvent>({ entity });
	}

	// Dispatch after the loop.
	dispatcher.update<TilesetLoadedEvent>();
}

void update_tilesets(entt::registry& registry)
{
	registry.ctx().get<CesiumTilesetServices>().asyncSystem.dispatchMainThreadTasks();

	// TODO: possibly make each view its own view group.
	// However this has some trade offs, has to be researched more.

	// Gather all view states from all cameras.
	std::vector<Cesium3DTilesSelection::ViewState> allViewStates;
	for (const auto [cameraEntity, projection, transform, rendersTo] :
		registry.view<engine::ActiveCamera, engine::PerspectiveProjection,
			engine::GlobalTransform, engine::Relation<engine::RendersTo>>()
				.each())
	{
		if (const std::optional<Cesium3DTilesSelection::ViewState> viewState =
			to_view_state(registry, projection, transform, rendersTo))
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
			const auto* renderContent = tile.getContent().getRenderContent();
			if (!renderContent)
			{
				return;
			}

			const auto* spawned = static_cast<const SpawnedTile*>(
				renderContent->getRenderResources());
			if (!spawned)
			{
				return;
			}

			const float percentage =
				renderContent->getLodTransitionFadePercentage();
			float opacity = fadingIn ? percentage : 1.0f - percentage;

			for (const entt::entity primitive : spawned->primitiveEntities)
			{
				// TODO: research and possibly use this TileOpacity,
				// as it's currently unused component in practice.
				registry.emplace_or_replace<TileOpacity>(primitive, opacity);
				allVisibleEntities.push_back(primitive);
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
			}
		}
	}
}

} // anonymous namespace

void Tileset::on_construct(entt::registry& registry, const entt::entity entity)
{
	const Tileset& tileset = registry.get<Tileset>(entity);
	CesiumTilesetServices& services = registry.ctx().get<CesiumTilesetServices>();

	OP_LOG_INFO("tiles3d: Tileset::on_construct fired (ion asset {})",
		tileset.ion.assetId);

	Cesium3DTilesSelection::TilesetExternals externals{
		.pAssetAccessor = services.assetAccessor,
		.pPrepareRendererResources =
			std::make_shared<ResourcePreparer>(registry, entity),
		.asyncSystem = services.asyncSystem
	};

	Cesium3DTilesSelection::TilesetOptions options{
		.maximumScreenSpaceError = tileset.maximumScreenSpaceError,
		.maximumCachedBytes = tileset.maximumCachedBytes,
		.enableLodTransitionPeriod = tileset.enableLodTransitionPeriod,
		.lodTransitionLength = tileset.lodTransitionLength,
	};

	registry.emplace<CesiumTileset>(entity,
		CesiumTileset{
			.tileset = std::make_unique<Cesium3DTilesSelection::Tileset>(
				externals, tileset.ion.assetId, tileset.ion.accessToken,
				options, std::string(CesiumIon::API_URL)),
		});

	OP_LOG_INFO("tiles3d: cesium tileset created (ion asset {})",
		tileset.ion.assetId);
}

void TilesPlugin::require(engine::Engine& engine)
{
	OP_REQUIRE_PLUGIN(TilesPlugin, engine::ThreadPoolPlugin);
	OP_REQUIRE_PLUGIN(TilesPlugin, engine::TimePlugin);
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

	core::ThreadPool& threadPool = registry.ctx().get<core::ThreadPool>();

	registry.ctx().emplace<CesiumTilesetServices>(
		CesiumTilesetServices{
			.asyncSystem = CesiumAsync::AsyncSystem(
				std::make_shared<TaskProcessor>(threadPool)),
			// TODO: understand gunzip accessor.
			.assetAccessor = std::make_shared<CesiumAsync::GunzipAssetAccessor>(
				std::make_shared<CesiumCurl::CurlAssetAccessor>()),
		});

	OP_ADD_SYSTEM(engine::Main, engine::PostUpdate, update_tilesets)
		.in<engine::VisibilitySet>();
	OP_ADD_SYSTEM(engine::Main, engine::PostUpdate, add_tileset_bounds);
}

} // namespace tiles3d