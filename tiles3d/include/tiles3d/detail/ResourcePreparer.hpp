#pragma once

#include <vector>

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

// ECS data created on the main thread.
// Cesium manages the lifecycle via IPrepareRendererResources::free().
struct TileResource
{
    std::vector<ecs::Entity> entities;
};

// Creates TileResource from glTF content.
// Cesium integration through IPrepareRendererResources.
class ResourcePreparer final :
    public Cesium3DTilesSelection::IPrepareRendererResources
{
public:
    ResourcePreparer(renderer::Device& device, ecs::World& world);

    // Tile content loading
    CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
        prepareInLoadThread(const CesiumAsync::AsyncSystem& asyncSystem,
            Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
            const glm::dmat4& transform,
            const std::any& rendererOptions) override;

    void* prepareInMainThread(Cesium3DTilesSelection::Tile& tile,
        void* pLoadThreadResult) override;

    void free(Cesium3DTilesSelection::Tile& tile,
        void* pLoadThreadResult, void* pMainThreadResult) noexcept override;

    // Raster overlays (not supported - inline stubs)
    void* prepareRasterInLoadThread(CesiumGltf::ImageAsset&,
        const std::any&) override { return nullptr; }

    void* prepareRasterInMainThread(CesiumRasterOverlays::RasterOverlayTile&,
        void*) override { return nullptr; }

    void freeRaster(const CesiumRasterOverlays::RasterOverlayTile&,
        void*, void*) noexcept override {}

    // Raster attachment (not supported - inline stubs)
    void attachRasterInMainThread(const Cesium3DTilesSelection::Tile&,
        int32_t, const CesiumRasterOverlays::RasterOverlayTile&,
        void*, const glm::dvec2&, const glm::dvec2&) override {}

    void detachRasterInMainThread(const Cesium3DTilesSelection::Tile&,
        int32_t, const CesiumRasterOverlays::RasterOverlayTile&,
        void*) noexcept override {}

private:
    renderer::Device* device_;
    ecs::World* world_;
};

} // namespace tiles3d
