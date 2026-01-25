#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/Tileset.hpp"

#include <iostream>
#include <cmath>
#include <unordered_set>

#include <glm/glm.hpp>

#include <Cesium3DTilesSelection/Tileset.h>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesContent/registerAllTileContentTypes.h>
#include <CesiumGeometry/OrientedBoundingBox.h>
#include <CesiumGeometry/BoundingSphere.h>
#include <CesiumCurl/CurlAssetAccessor.h>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#undef near
#undef far

#include "renderer/Device.hpp"
#include "ecs/World.hpp"
#include "core/ThreadPool.hpp"
#include "engine/View.hpp"
#include "engine/components/Hidden.hpp"
#include "engine/components/PointCloud.hpp"
#include "tiles3d/detail/TaskProcessor.hpp"
#include "tiles3d/detail/PrepareResources.hpp"

namespace tiles3d
{

// Mirror of TileMainResource from PrepareResources.cpp
struct TileRenderResource
{
    std::vector<ecs::Entity> entities;
};

struct Tileset::Impl
{
    std::unique_ptr<Cesium3DTilesSelection::Tileset> cesium;
    ecs::World* world = nullptr;
    glm::dvec3 worldOffset{0.0};
    bool offsetInitialized = false;
    int frameCount = 0;
};

Tileset::Tileset(const TilesetDesc& desc, renderer::Device& device,
    ecs::World& world, core::ThreadPool& threadPool)
    : impl_(std::make_unique<Impl>())
{
    impl_->world = &world;

    Cesium3DTilesContent::registerAllTileContentTypes();

    auto taskProcessor = std::make_shared<TaskProcessor>(threadPool);

    auto logger = spdlog::stdout_color_mt("cesium");
    logger->set_level(spdlog::level::warn);

    Cesium3DTilesSelection::TilesetExternals externals{
        .pAssetAccessor = std::make_shared<CesiumCurl::CurlAssetAccessor>(),
        .pPrepareRendererResources = std::make_shared<PrepareResources>(device, world),
        .asyncSystem = CesiumAsync::AsyncSystem(taskProcessor),
        .pLogger = logger
    };

    Cesium3DTilesSelection::TilesetOptions options;
    options.enableFogCulling = false;
    options.enableFrustumCulling = true;
    options.enableOcclusionCulling = false;
    options.maximumScreenSpaceError = 16.0;
    options.preloadAncestors = true;
    options.preloadSiblings = true;
    options.maximumSimultaneousTileLoads = 8;
    options.mainThreadLoadingTimeLimit = 5.0;
    options.maximumCachedBytes = 512LL * 1024 * 1024;

    impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
        externals, desc.url, options
    );
}

Tileset::~Tileset() = default;

TilesetUpdateResult Tileset::update(std::span<const engine::View> views)
{
    if (views.empty())
        return TilesetUpdateResult{};

    // Tick cesium async systems
    impl_->cesium->getExternals().pAssetAccessor->tick();
    impl_->cesium->loadTiles();

    // Initialize world offset from root tile transform (once)
    if (!impl_->offsetInitialized)
    {
        if (auto* root = impl_->cesium->getRootTile())
        {
            const auto& transform = root->getTransform();
            impl_->worldOffset = glm::dvec3(transform[3]);
            impl_->offsetInitialized = true;

            std::cout << "[tiles3d] Root transform translation: ("
                      << impl_->worldOffset.x << ", "
                      << impl_->worldOffset.y << ", "
                      << impl_->worldOffset.z << ")\n";

            const auto& bv = root->getBoundingVolume();
            if (auto* obb = std::get_if<CesiumGeometry::OrientedBoundingBox>(&bv))
            {
                auto c = obb->getCenter();
                std::cout << "[tiles3d] Root OBB center: ("
                          << c.x << ", " << c.y << ", " << c.z << ")\n";
            }
            else if (auto* sphere = std::get_if<CesiumGeometry::BoundingSphere>(&bv))
            {
                auto c = sphere->getCenter();
                std::cout << "[tiles3d] Root sphere center: ("
                          << c.x << ", " << c.y << ", " << c.z << ")\n";
            }
        }
    }

    // Build ViewStates
    std::vector<Cesium3DTilesSelection::ViewState> viewStates;
    viewStates.reserve(views.size());

    for (const auto& view : views)
    {
        // Convert camera from engine Y-up to cesium Z-up.
        // Transform: (x, y, z) -> (x, -z, y)
        glm::dvec3 position(view.position.x, -view.position.z, view.position.y);

        // Extract direction from rotation matrix columns (Y-up)
        // Column 2 is -forward in our convention
        glm::dvec3 forwardYup = -glm::normalize(glm::dvec3(view.rotation[2]));
        glm::dvec3 upYup = glm::normalize(glm::dvec3(view.rotation[1]));

        // Convert direction/up from Y-up to Z-up: (x, y, z) -> (x, -z, y)
        glm::dvec3 forward(forwardYup.x, -forwardYup.z, forwardYup.y);
        glm::dvec3 up(upYup.x, -upYup.z, upYup.y);

        double vFov = 2.0 * std::atan(1.0 / view.projection[1][1]);
        double hFov = 2.0 * std::atan(1.0 / view.projection[0][0]);

        viewStates.emplace_back(
            position, forward, up,
            glm::dvec2(view.viewport.width, view.viewport.height),
            hFov, vFov
        );
    }

    // Update cesium
    auto& group = impl_->cesium->getDefaultViewGroup();
    const auto& result = impl_->cesium->updateViewGroup(group, viewStates);

    // Debug every 60 frames
    if (impl_->frameCount++ % 60 == 0 && !viewStates.empty())
    {
        const auto& pos = viewStates[0].getPosition();
        const auto& dir = viewStates[0].getDirection();
        std::cout << "[tiles3d] cam: (" << pos.x << ", " << pos.y << ", " << pos.z << ")"
                  << " dir: (" << dir.x << ", " << dir.y << ", " << dir.z << ")"
                  << " tiles: " << result.tilesToRenderThisFrame.size() << "\n";
    }

    // Visibility sync - collect all visible entity IDs
    std::unordered_set<uint32_t> visible;
    for (const auto& tile : result.tilesToRenderThisFrame)
    {
        if (auto* content = tile->getContent().getRenderContent())
        {
            if (auto* res = static_cast<TileRenderResource*>(content->getRenderResources()))
            {
                for (auto entity : res->entities)
                {
                    visible.insert(entity.id());
                }
            }
        }
    }

    for (auto entity : impl_->world->view<engine::PointCloud>())
    {
        bool show = visible.contains(entity.id());
        bool hidden = impl_->world->has<engine::Hidden>(entity);

        if (show && hidden)
            impl_->world->remove<engine::Hidden>(entity);
        else if (!show && !hidden)
            impl_->world->emplace<engine::Hidden>(entity);
    }

    return TilesetUpdateResult{
        .tilesRendered = result.tilesToRenderThisFrame.size()
    };
}

} // namespace tiles3d
