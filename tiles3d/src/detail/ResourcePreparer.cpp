#include "tiles3d/detail/ResourcePreparer.hpp"

#include <utility>
#include <variant>
#include <vector>

#include <entt/entt.hpp>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesSelection/TileLoadResult.h>
#include <CesiumAsync/AsyncSystem.h>
#include <CesiumGltf/Model.h>
#include <CesiumGltfContent/GltfUtilities.h>

#include "core/Log.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "tiles3d/TilesPlugin.hpp"
#include "tiles3d/detail/Gltf.hpp"

namespace tiles3d
{

// "tileTransform" is already propagated from all the parent tiles
// in the JSON schema.
CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
ResourcePreparer::prepareInLoadThread(
	const CesiumAsync::AsyncSystem& asyncSystem,
	Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
	const glm::dmat4& tileTransform, const std::any& /*rendererOptions*/)
{
	void* pRenderResources = nullptr;

	if (const CesiumGltf::Model* model =
		std::get_if<CesiumGltf::Model>(&tileLoadResult.contentKind))
	{
		pRenderResources = new LoadedTile{
			.model = gltf::load_model(*model),
			// RTC center is legacy for B3DM.
			.transform =
				CesiumGltfContent::GltfUtilities::applyGltfUpAxisTransform(
					*model,
					CesiumGltfContent::GltfUtilities::applyRtcCenter(
						*model, tileTransform)),
		};
	}
	else
	{
		// TODO: handle external and unknown content kind.
	}

	return asyncSystem.createResolvedFuture(
		Cesium3DTilesSelection::TileLoadResultAndRenderResources{
			.result = std::move(tileLoadResult),
			.pRenderResources = pRenderResources,
		});
}

void* ResourcePreparer::prepareInMainThread(Cesium3DTilesSelection::Tile& tile,
	void* pLoadThreadResult)
{
	LoadedTile* loadThreadResult =
		static_cast<LoadedTile*>(pLoadThreadResult);

	// Log the tile's ECEF placement so the camera can be aimed there.
	const glm::dvec3 tilePosition =
		glm::dvec3(loadThreadResult->transform[3]);
	OP_LOG_INFO("tiles3d tile loaded at ECEF ({}, {}, {})",
		tilePosition.x, tilePosition.y, tilePosition.z);

	const entt::entity tileEntity = registry_.create();
	registry_.emplace<engine::Transform>(tileEntity,
		engine::Transform{ loadThreadResult->transform });
	registry_.emplace<engine::Relation<engine::ChildOf>>(tileEntity,
		tilesetEntity_);
	registry_.emplace<Tile>(tileEntity,
		Tile{ .geometricError = tile.getGeometricError() });

	std::vector<entt::entity> primitiveEntities;

	std::vector<std::pair<const LoadedGltfNode*, glm::dmat4>> stack;
	for (const LoadedGltfNode& rootNode : loadThreadResult->model.rootNodes)
	{
		stack.emplace_back(&rootNode, glm::dmat4{ 1.0 });
	}

	while (!stack.empty())
	{
		const auto [node, parentTransform] = stack.back();
		stack.pop_back();

		const glm::dmat4 nodeTransform = parentTransform * node->transform;

		if (node->mesh)
		{
			for (const auto& primitive : node->mesh->primitives)
			{
				std::visit(
					[&](const engine::Points& points)
					{
						const entt::entity primitiveEntity = registry_.create();
						registry_.emplace<engine::Transform>(primitiveEntity,
							engine::Transform{ nodeTransform });
						registry_.emplace<engine::Relation<engine::ChildOf>>(
							primitiveEntity, tileEntity);
						registry_.emplace<engine::PointCloud>(primitiveEntity);
						registry_.emplace<engine::Points>(primitiveEntity,
							points);
						// Cesium owns tile visibility; opt this entity out of
						// the engine's cull so update_tilesets drives it.
						registry_.emplace<engine::CustomVisibilityCheck>(
							primitiveEntity);
						primitiveEntities.push_back(primitiveEntity);
					},
					primitive->content);
			}
		}

		for (const LoadedGltfNode& child : node->children)
		{
			stack.emplace_back(&child, nodeTransform);
		}
	}

	delete loadThreadResult;

	return new SpawnedTile{
		.tileEntity = tileEntity,
		.primitiveEntities = std::move(primitiveEntities),
	};
}

void ResourcePreparer::free(Cesium3DTilesSelection::Tile& /*tile*/,
	void* pLoadThreadResult, void* pMainThreadResult) noexcept
{
	// Load-thread result (if the main-thread never consumed it).
	delete static_cast<LoadedTile*>(pLoadThreadResult);

	// Main-thread result: destroy the tile's entities.
	if (pMainThreadResult)
	{
		auto* spawned =
			static_cast<SpawnedTile*>(pMainThreadResult);
		for (const entt::entity primitiveEntity : spawned->primitiveEntities)
		{
			registry_.destroy(primitiveEntity);
		}
		registry_.destroy(spawned->tileEntity);
		delete spawned;
	}
}

// Unused below.

void* ResourcePreparer::prepareRasterInLoadThread(
	CesiumImage::ImageAsset& /*image*/, const std::any& /*rendererOptions*/)
{
	return nullptr;
}

void* ResourcePreparer::prepareRasterInMainThread(
	CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
	void* /*pLoadThreadResult*/)
{
	return nullptr;
}

void ResourcePreparer::freeRaster(
	const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
	void* /*pLoadThreadResult*/, void* /*pMainThreadResult*/) noexcept
{
}

void ResourcePreparer::attachRasterInMainThread(
	const Cesium3DTilesSelection::Tile& /*tile*/,
	int32_t /*overlayTextureCoordinateID*/,
	const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
	void* /*pMainThreadRendererResources*/, const glm::dvec2& /*translation*/,
	const glm::dvec2& /*scale*/)
{
}

void ResourcePreparer::detachRasterInMainThread(
	const Cesium3DTilesSelection::Tile& /*tile*/,
	int32_t /*overlayTextureCoordinateID*/,
	const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
	void* /*pMainThreadRendererResources*/) noexcept
{
}

} // namespace tiles3d
