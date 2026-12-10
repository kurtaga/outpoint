#include "tiles3d/detail/ResourcePreparer.hpp"

#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <entt/entt.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <Cesium3DTilesSelection/BoundingVolume.h>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesSelection/TileLoadResult.h>
#include <CesiumGeometry/OrientedBoundingBox.h>
#include <CesiumAsync/AsyncSystem.h>
#include <CesiumGltf/Model.h>
#include <CesiumGltfContent/GltfUtilities.h>
#include <tracy/Tracy.hpp>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/GaussianSplatPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "gltf/Gltf.hpp"
#include "tiles3d/TilesPlugin.hpp"

namespace tiles3d
{

// "tileTransform" is tile's transform from the JSON schema,
// already propagated from all the parent tiles in the JSON schema.
CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
ResourcePreparer::prepareInLoadThread(
	const CesiumAsync::AsyncSystem& asyncSystem,
	Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
	const glm::dmat4& tileTransform, const std::any& /*rendererOptions*/)
{
	ZoneScopedN("Convert tile");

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
	ZoneScopedN("Spawn tile");

	auto* loadThreadResult = static_cast<LoadedTile*>(pLoadThreadResult);

	const CesiumGeometry::OrientedBoundingBox tileObb =
		Cesium3DTilesSelection::getOrientedBoundingBoxFromBoundingVolume(
			tile.getBoundingVolume());

	// World transforms are set here, not left to propagate_world_transforms:
	// cesium can select the tile before that system next runs, and a tile
	// without a WorldTransform is not drawn. With REPLACE refinement its parent
	// is already gone, which shows as a hole.
	const auto* tilesetWorldTransform =
		registry_.try_get<engine::WorldTransform>(tilesetEntity_);
	const glm::dmat4 tileToWorld = (tilesetWorldTransform
		? tilesetWorldTransform->localToWorld
		: glm::dmat4{ 1.0 }) * loadThreadResult->transform;

	const entt::entity tileEntity = registry_.create();
	registry_.emplace<engine::LocalTransform>(tileEntity,
		engine::LocalTransform{ loadThreadResult->transform });
	registry_.emplace<engine::WorldTransform>(tileEntity,
		engine::WorldTransform{ tileToWorld });
	registry_.emplace<engine::Relation<engine::ChildOf>>(tileEntity,
		tilesetEntity_);
	registry_.emplace<Tile>(tileEntity,
		Tile{
			.geometricError = tile.getGeometricError(),
			.cesium = &tile,
		});

	// cesium-native bakes the tile transform into the bounding volume.
	// So undo it here and let compute_world_bounds put it back
	// through correctly propagated WorldTransform.
	// I believe cesium-unreal does the same inverse, see
	// https://github.com/CesiumGS/cesium-unreal/blob/main/Source/CesiumRuntime/Private/CalcBounds.h.
	registry_.emplace<engine::LocalBounds>(tileEntity,
		engine::LocalBounds{
			math::Obb<double>{
				.center = tileObb.getCenter(),
				.halfAxesBasis = tileObb.getHalfAxes(),
				// glm::affineInverse is optimized inverse for affine
				// matrices.
			}.transform(glm::affineInverse(loadThreadResult->transform)) });

	std::vector<entt::entity> primitiveEntities;

	// A stack with a pair of a node and its parent's localToParent.
	std::vector<std::pair<gltf::LoadedGltfNode*, glm::dmat4>> nodeStack;
	nodeStack.reserve(loadThreadResult->model.rootNodes.size());
	for (gltf::LoadedGltfNode& rootNode : loadThreadResult->model.rootNodes)
	{
		nodeStack.emplace_back(&rootNode, glm::dmat4{ 1.0 });
	}

	while (!nodeStack.empty())
	{
		const auto [node, parentTransform] = nodeStack.back();
		nodeStack.pop_back();

		const glm::dmat4 nodeTransform = parentTransform * node->localToParent;

		if (node->mesh)
		{
			for (gltf::LoadedGltfPrimitive& primitive : node->mesh->primitives)
			{
				const entt::entity primitiveEntity = registry_.create();
				// Cesium owns tile visibility.
				// Make this entity opt out of the engine's culling.
				registry_.emplace<engine::HasCustomVisibilityCheck>(
					primitiveEntity);
				registry_.emplace<engine::LocalTransform>(primitiveEntity,
					engine::LocalTransform{ nodeTransform });
				registry_.emplace<engine::WorldTransform>(primitiveEntity,
					engine::WorldTransform{ tileToWorld * nodeTransform });
				registry_.emplace<engine::Relation<engine::ChildOf>>(
					primitiveEntity, tileEntity);
				registry_.emplace<engine::LocalBounds>(primitiveEntity,
						engine::LocalBounds{ primitive.aabb });

				std::visit(
					[&]<typename T>(T&& content)
					{
						using Content = std::decay_t<T>;
						if constexpr (std::is_same_v<Content, engine::Points>)
						{
							registry_.emplace<engine::PointCloud>(
								primitiveEntity,
								static_cast<uint32_t>(
									content.data.size()));
							registry_.emplace<engine::Points>(
								primitiveEntity, std::forward<T>(content));
						}
						else if constexpr (std::is_same_v<Content, std::pair<
							engine::Gaussians,
							std::optional<engine::SphericalHarmonics>>>)
						{
							auto& [gaussians, sphericalHarmonics] = content;

							registry_.emplace<engine::GaussianSplat>(
								primitiveEntity,
								static_cast<uint32_t>(gaussians.data.size()));
							registry_.emplace<engine::Gaussians>(
								primitiveEntity, std::move(gaussians));

							if (sphericalHarmonics)
							{
								registry_.emplace<engine::SphericalHarmonics>(
									primitiveEntity,
									std::move(*sphericalHarmonics));
							}
						}

						else
						{
							OP_ASSERT(false &&
								"Unhandled LoadedGltfContent type");
						}
					},
					std::move(primitive.content));

				primitiveEntities.push_back(primitiveEntity);
			}
		}

		for (gltf::LoadedGltfNode& child : node->children)
		{
			nodeStack.emplace_back(&child, nodeTransform);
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
		auto* spawned = static_cast<SpawnedTile*>(pMainThreadResult);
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
	std::int32_t /*overlayTextureCoordinateID*/,
	const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
	void* /*pMainThreadRendererResources*/, const glm::dvec2& /*translation*/,
	const glm::dvec2& /*scale*/)
{
}

void ResourcePreparer::detachRasterInMainThread(
	const Cesium3DTilesSelection::Tile& /*tile*/,
	std::int32_t /*overlayTextureCoordinateID*/,
	const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
	void* /*pMainThreadRendererResources*/) noexcept
{
}

} // namespace tiles3d