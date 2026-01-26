#pragma once

#include <set>

#include <Cesium3DTilesSelection/IPrepareRendererResources.h>

#include "ecs/Entity.hpp"

namespace renderer
{

class Device;

} // namespace renderer

namespace ecs
{

class World;

} // namespace ecs

namespace tiles3d
{

class PrepareResources final :
    public Cesium3DTilesSelection::IPrepareRendererResources
{
public:
    PrepareResources(renderer::Device& device, ecs::World& world,
        std::set<ecs::Entity>& managedEntities);

    // Raster overlays (not supported)
    void* prepareRasterInLoadThread(CesiumGltf::ImageAsset& image,
        const std::any& rendererOptions) override;

    void* prepareRasterInMainThread(
        CesiumRasterOverlays::RasterOverlayTile& rasterTile,
        void* pLoadThreadResult) override;

    void freeRaster(
        const CesiumRasterOverlays::RasterOverlayTile& rasterTile,
        void* pLoadThreadResult,void* pMainThreadResult) noexcept override;

    // Tile content
    CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
        prepareInLoadThread(const CesiumAsync::AsyncSystem& asyncSystem,
            Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
            const glm::dmat4& transform, 
            const std::any& rendererOptions) override;

    void* prepareInMainThread(Cesium3DTilesSelection::Tile& tile,
        void* pLoadThreadResult) override;

    void free(Cesium3DTilesSelection::Tile& tile,
        void* pLoadThreadResult, void* pMainThreadResult) noexcept override;

    // Raster attachment (not supported)
    void attachRasterInMainThread(const Cesium3DTilesSelection::Tile& tile,
        int32_t overlayTextureCoordinateID,
        const CesiumRasterOverlays::RasterOverlayTile& rasterTile,
        void* pMainThreadRendererResources,
        const glm::dvec2& translation, const glm::dvec2& scale) override;

    void detachRasterInMainThread(const Cesium3DTilesSelection::Tile& tile,
        int32_t overlayTextureCoordinateID,
        const CesiumRasterOverlays::RasterOverlayTile& rasterTile,
        void* pMainThreadRendererResources) noexcept override;

private:
    renderer::Device* device_;
    ecs::World* world_;
    std::set<ecs::Entity>* managedEntities_;
};

} // namespace tiles3d
