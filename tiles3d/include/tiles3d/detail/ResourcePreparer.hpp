#pragma once

#include <any>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <Cesium3DTilesSelection/IPrepareRendererResources.h>

#include "tiles3d/detail/Gltf.hpp" // propagates entt

namespace tiles3d
{

struct LoadedTile
{
	LoadedGltfModel model;
	glm::dmat4 transform{};
};

struct SpawnedTile
{
	entt::entity tileEntity;
	std::vector<entt::entity> primitiveEntities;
};

class ResourcePreparer final
	: public Cesium3DTilesSelection::IPrepareRendererResources
{
public:
	ResourcePreparer(entt::registry& registry, entt::entity tilesetEntity)
		: registry_(registry), tilesetEntity_(tilesetEntity)
	{
	}

	CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
		prepareInLoadThread(const CesiumAsync::AsyncSystem& asyncSystem,
			Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
			const glm::dmat4& tileTransform,
			const std::any& rendererOptions) override;

	void* prepareInMainThread(Cesium3DTilesSelection::Tile& tile,
		void* pLoadThreadResult) override;

	void free(Cesium3DTilesSelection::Tile& tile,
		void* pLoadThreadResult, void* pMainThreadResult) noexcept override;

	// Not supported yet below.

	void* prepareRasterInLoadThread(CesiumImage::ImageAsset& image,
		const std::any& rendererOptions) override;

	void* prepareRasterInMainThread(
		CesiumRasterOverlays::RasterOverlayTile& rasterTile,
		void* pLoadThreadResult) override;

	void freeRaster(const CesiumRasterOverlays::RasterOverlayTile& rasterTile,
		void* pLoadThreadResult, void* pMainThreadResult) noexcept override;

	void attachRasterInMainThread(const Cesium3DTilesSelection::Tile& tile,
		std::int32_t overlayTextureCoordinateID,
		const CesiumRasterOverlays::RasterOverlayTile& rasterTile,
		void* pMainThreadRendererResources, const glm::dvec2& translation,
		const glm::dvec2& scale) override;

	void detachRasterInMainThread(const Cesium3DTilesSelection::Tile& tile,
		std::int32_t overlayTextureCoordinateID,
		const CesiumRasterOverlays::RasterOverlayTile& rasterTile,
		void* pMainThreadRendererResources) noexcept override;

private:
	entt::registry& registry_;
	entt::entity tilesetEntity_;
};

} // namespace tiles3d