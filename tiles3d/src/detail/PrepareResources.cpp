#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/detail/PrepareResources.hpp"
#include "tiles3d/detail/Content.hpp"

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumGltf/Model.h>
#include <Cesium3DTilesSelection/Tile.h>

#include "renderer/Device.hpp"
#include "ecs/World.hpp"
#include "engine/Factories.hpp"

namespace tiles3d
{

// Data passed from load thread to main thread
using LoadThreadResult = std::vector<LoadedPrimitive>;

// Resource created in main thread (entities for cleanup)
struct TileMainResource
{
    std::vector<ecs::Entity> entities;
};

PrepareResources::PrepareResources(renderer::Device& device, ecs::World& world,
    std::set<ecs::Entity>& managedEntities)
    : device_(&device), world_(&world), managedEntities_(&managedEntities)
{
}

CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
PrepareResources::prepareInLoadThread(
    const CesiumAsync::AsyncSystem& asyncSystem,
    Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
    const glm::dmat4& tileTransform,
    const std::any& /*rendererOptions*/)
{
    Cesium3DTilesSelection::TileLoadResultAndRenderResources out;
    out.result = std::move(tileLoadResult);

    CesiumGltf::Model* model = std::get_if<CesiumGltf::Model>(&out.result.contentKind);
    if (!model)
    {
        out.pRenderResources = nullptr;
        return asyncSystem.createResolvedFuture(std::move(out));
    }

    auto data = std::make_unique<LoadThreadResult>(content::load(*model, tileTransform));

    out.pRenderResources = data.release();
    return asyncSystem.createResolvedFuture(std::move(out));
}

void* PrepareResources::prepareInMainThread(Cesium3DTilesSelection::Tile& /*tile*/,
    void* pLoadThreadResult)
{
    auto* primitives = static_cast<LoadThreadResult*>(pLoadThreadResult);
    if (!primitives || primitives->empty())
    {
        delete primitives;
        return nullptr;
    }

    auto main = std::make_unique<TileMainResource>();

    for (auto& prim : *primitives)
    {
        std::visit([&](auto& data)
        {
            using T = std::decay_t<decltype(data)>;

            if constexpr (std::is_same_v<T, std::vector<engine::Point>>)
            {
                if (!data.empty())
                {
                    auto entity = engine::factory::create_point_cloud(
                        *device_,
                        *world_,
                        data,
                        prim.transform,
                        ecs::NullEntity,
                        true // hidden - visibility controlled by Tileset::update()
                    );
                    main->entities.push_back(entity);
                    managedEntities_->insert(entity);
                }
            }
            // Future: else if constexpr (std::is_same_v<T, std::vector<engine::Splat>>) { ... }
        }, prim.content);
    }

    delete primitives;

    if (main->entities.empty())
    {
        return nullptr;
    }

    return main.release();
}

void PrepareResources::free(Cesium3DTilesSelection::Tile& /*tile*/,
    void* pLoadThreadResult, void* pMainThreadResult) noexcept
{
    delete static_cast<LoadThreadResult*>(pLoadThreadResult);

    auto* main = static_cast<TileMainResource*>(pMainThreadResult);
    if (main)
    {
        for (auto entity : main->entities)
        {
            managedEntities_->erase(entity);
            world_->destroy(entity);
        }
        delete main;
    }
}

// Raster overlays not supported.
void* PrepareResources::prepareRasterInLoadThread(
    CesiumGltf::ImageAsset& /*image*/,
    const std::any& /*rendererOptions*/)
{
    return nullptr;
}

void* PrepareResources::prepareRasterInMainThread(
    CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pLoadThreadResult*/)
{
    return nullptr;
}

void PrepareResources::freeRaster(
    const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pLoadThreadResult*/,
    void* /*pMainThreadResult*/) noexcept
{
}

void PrepareResources::attachRasterInMainThread(
    const Cesium3DTilesSelection::Tile& /*tile*/,
    int32_t /*overlayTextureCoordinateID*/,
    const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pMainThreadRendererResources*/,
    const glm::dvec2& /*translation*/,
    const glm::dvec2& /*scale*/)
{
}

void PrepareResources::detachRasterInMainThread(
    const Cesium3DTilesSelection::Tile& /*tile*/,
    int32_t /*overlayTextureCoordinateID*/,
    const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pMainThreadRendererResources*/) noexcept
{
}

} // namespace tiles3d
