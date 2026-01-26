#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/Tileset.hpp"

#include <cmath>
#include <unordered_set>

#include <glm/glm.hpp>

#include <Cesium3DTilesSelection/Tileset.h>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesSelection/BoundingVolume.h>
#include <Cesium3DTilesContent/registerAllTileContentTypes.h>
#include <CesiumCurl/CurlAssetAccessor.h>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#undef near
#undef far

#include "renderer/Device.hpp"
#include "ecs/Entity.hpp"
#include "ecs/World.hpp"
#include "core/ThreadPool.hpp"
#include "engine/View.hpp"
#include "engine/Factories.hpp"
#include "engine/Coordinates.hpp"
#include "tiles3d/detail/TaskProcessor.hpp"
#include "tiles3d/detail/ResourcePreparer.hpp"

namespace tiles3d
{

namespace
{

Cesium3DTilesSelection::ViewState to_view_state(const engine::View& view)
{
    using namespace engine::coords;

    glm::dvec3 position = glm::dvec3(Y_UP_TO_Z_UP *
        glm::dvec4(view.position, 1.0));

    // Extract direction from rotation matrix 
    // Y-up convention: column 2 is -forward
    glm::dvec3 forwardYup = -glm::normalize(glm::dvec3(view.rotation[2]));
    glm::dvec3 upYup = glm::normalize(glm::dvec3(view.rotation[1]));

    glm::dvec3 forwardZUp = glm::dvec3(Y_UP_TO_Z_UP *
        glm::dvec4(forwardYup, 0.0));
    glm::dvec3 upZUp = glm::dvec3(Y_UP_TO_Z_UP *
        glm::dvec4(upYup, 0.0));

    double verticalFov = 2.0 * std::atan(1.0 /
        view.projection[1][1]);
    double horizontalFov = 2.0 * std::atan(1.0 /
        view.projection[0][0]);

    return Cesium3DTilesSelection::ViewState(position, forwardZUp, upZUp,
        glm::dvec2(view.viewport.width, view.viewport.height), horizontalFov,
        verticalFov);
}

// Collect all entities from tiles that should render this frame
std::vector<ecs::Entity> collect_visible_entities(
    const std::vector<Cesium3DTilesSelection::Tile::ConstPointer>& tiles)
{
    std::vector<ecs::Entity> result;
    for (const auto& tile : tiles)
    {
        if (auto* content = tile->getContent().getRenderContent())
        {
            if (auto* res = static_cast<TileResource*>(content->getRenderResources()))
            {
                for (auto entity : res->entities)
                {
                    result.push_back(entity);
                }
            }
        }
    }
    return result;
}

} // anonymous namespace

struct Tileset::Impl
{
    std::unique_ptr<Cesium3DTilesSelection::Tileset> cesium;
    ecs::World* world = nullptr;

    // Previous frame's visible entities (for diffing)
    std::vector<ecs::Entity> prevVisible;

#if TILES3D_ENABLE_METRICS
    TilesetMetrics metrics_;
#endif

    // Callback fired once when root tile loads
    std::function<void(const glm::dvec3&)> onRootLoadedCallback;
};

Tileset::Tileset(const TilesetDesc& desc, renderer::Device& device,
    ecs::World& world, core::ThreadPool& threadPool)
    : impl_(std::make_unique<Impl>())
{
    impl_->world = &world;

    Cesium3DTilesContent::registerAllTileContentTypes();

    auto taskProcessor = std::make_shared<TaskProcessor>(threadPool);

    auto logger = spdlog::stdout_color_mt("cesium");
    logger->set_level(spdlog::level::trace);

    Cesium3DTilesSelection::TilesetExternals externals{
        .pAssetAccessor = std::make_shared<CesiumCurl::CurlAssetAccessor>(),
        .pPrepareRendererResources = std::make_shared<ResourcePreparer>(device, world),
        .asyncSystem = CesiumAsync::AsyncSystem(taskProcessor),
        .pLogger = logger
    };

    Cesium3DTilesSelection::TilesetOptions options;
    options.enableFogCulling = false;
    options.enableFrustumCulling = true;
    options.enableOcclusionCulling = false;
    options.maximumScreenSpaceError = desc.maxScreenSpaceError;
    options.preloadAncestors = true;
    options.preloadSiblings = true;
    options.maximumSimultaneousTileLoads = desc.maxSimultaneousLoads;
    options.mainThreadLoadingTimeLimit = 5.0;
    options.maximumCachedBytes = 512LL * 1024 * 1024;

    // Create tileset from URI or Cesium ion
    if (!desc.uri.empty())
    {
        impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
            externals, desc.uri, options);
    }
    else if (desc.ion && desc.ion->assetId != 0)
    {
        impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
            externals, desc.ion->assetId, desc.ion->accessToken,
            options, desc.ion->apiUrl);
    }
    else
    {
        assert(false && "TilesetDesc must have either url or ion set");
    }
}

Tileset::~Tileset() = default;

void Tileset::update(std::span<const engine::View> views)
{
    if (views.empty())
    {
        return;
    }

    impl_->cesium->getExternals().pAssetAccessor->tick();
    impl_->cesium->loadTiles();

    // Fire onRootLoaded callback once when root tile becomes available.
    if (impl_->onRootLoadedCallback)
    {
        if (auto* root = impl_->cesium->getRootTile())
        {
            using namespace engine::coords;

            glm::dvec3 centerZUp = Cesium3DTilesSelection::
                getBoundingVolumeCenter(root->getBoundingVolume());
            glm::dvec3 centerYUp = glm::dvec3(Z_UP_TO_Y_UP *
                glm::dvec4(centerZUp, 1.0));

            impl_->onRootLoadedCallback(centerYUp);

            // Invalidate the callback.
            impl_->onRootLoadedCallback = nullptr;
        }
    }

    std::vector<Cesium3DTilesSelection::ViewState> viewStates;
    viewStates.reserve(views.size());
    for (const auto& view : views)
    {
        viewStates.push_back(to_view_state(view));
    }

    auto& group = impl_->cesium->getDefaultViewGroup();
    const auto& result = impl_->cesium->updateViewGroup(group, viewStates);

    // Collect currently visible entities
    auto visible = collect_visible_entities(result.tilesToRenderThisFrame);

    // Build set for O(1) lookup
    std::unordered_set<uint32_t> visibleIds;
    for (auto e : visible)
    {
        visibleIds.insert(e.id());
    }

    // Hide entities that were visible but aren't anymore
    // (check isAlive since Cesium may have destroyed them via free())
    for (auto entity : impl_->prevVisible)
    {
        if (impl_->world->isAlive(entity) && !visibleIds.contains(entity.id()))
        {
            engine::factory::hide(*impl_->world, entity);
        }
    }

    // Show entities that are visible now
    for (auto entity : visible)
    {
        engine::factory::show(*impl_->world, entity);
    }

    // Save for next frame
    impl_->prevVisible = std::move(visible);

#if TILES3D_ENABLE_METRICS
    impl_->metrics_ = TilesetMetrics{
        .tilesRendered = result.tilesToRenderThisFrame.size(),
        .tilesLoading = static_cast<size_t>(
            result.workerThreadTileLoadQueueLength + result.mainThreadTileLoadQueueLength),
        .tilesTotal = static_cast<size_t>(impl_->cesium->getNumberOfTilesLoaded())
    };
#endif
}

#if TILES3D_ENABLE_METRICS
TilesetMetrics Tileset::metrics() const
{
    return impl_->metrics_;
}
#endif

void Tileset::onRootLoaded(std::function<void(const glm::dvec3& center)> callback)
{
    impl_->onRootLoadedCallback = std::move(callback);
}

} // namespace tiles3d
