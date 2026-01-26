#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/Tileset.hpp"

#include <cmath>
#include <set>
#include <unordered_set>

#include <glm/glm.hpp>

#include <Cesium3DTilesSelection/Tileset.h>
#include <Cesium3DTilesSelection/Tile.h>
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
#include "tiles3d/detail/PrepareResources.hpp"

namespace tiles3d
{

// Mirror of TileMainResource from PrepareResources.cpp
struct TileRenderResource
{
    std::vector<ecs::Entity> entities;
};

namespace
{

Cesium3DTilesSelection::ViewState toViewState(const engine::View& view)
{
    const auto& M = engine::coords::Y_UP_TO_Z_UP;

    glm::dvec3 position = glm::dvec3(M * glm::dvec4(view.position, 1.0));

    // Extract direction from rotation matrix (Y-up convention: column 2 is -forward)
    glm::dvec3 forwardYup = -glm::normalize(glm::dvec3(view.rotation[2]));
    glm::dvec3 upYup = glm::normalize(glm::dvec3(view.rotation[1]));

    glm::dvec3 forward = glm::dvec3(M * glm::dvec4(forwardYup, 0.0));
    glm::dvec3 up = glm::dvec3(M * glm::dvec4(upYup, 0.0));

    double vFov = 2.0 * std::atan(1.0 / view.projection[1][1]);
    double hFov = 2.0 * std::atan(1.0 / view.projection[0][0]);

    return Cesium3DTilesSelection::ViewState(
        position, forward, up,
        glm::dvec2(view.viewport.width, view.viewport.height),
        hFov, vFov
    );
}

std::unordered_set<uint32_t> collectVisibleEntityIds(
    const std::vector<Cesium3DTilesSelection::Tile::ConstPointer>& tiles)
{
    std::unordered_set<uint32_t> visible;
    for (const auto& tile : tiles)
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
    return visible;
}

void syncVisibility(ecs::World& world,
    const std::set<ecs::Entity>& managedEntities,
    const std::unordered_set<uint32_t>& visibleIds)
{
    for (ecs::Entity entity : managedEntities)
    {
        if (visibleIds.contains(entity.id()))
            engine::factory::show(world, entity);
        else
            engine::factory::hide(world, entity);
    }
}

} // anonymous namespace

struct Tileset::Impl
{
    std::unique_ptr<Cesium3DTilesSelection::Tileset> cesium;
    ecs::World* world = nullptr;
    std::set<ecs::Entity> managedEntities;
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
        .pPrepareRendererResources = std::make_shared<PrepareResources>(device, world, impl_->managedEntities),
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
    {
        return TilesetUpdateResult{};
    }

    impl_->cesium->getExternals().pAssetAccessor->tick();
    impl_->cesium->loadTiles();

    std::vector<Cesium3DTilesSelection::ViewState> viewStates;
    viewStates.reserve(views.size());
    for (const auto& view : views)
    {
        viewStates.push_back(toViewState(view));
    }

    auto& group = impl_->cesium->getDefaultViewGroup();
    const auto& result = impl_->cesium->updateViewGroup(group, viewStates);

    auto visibleIds = collectVisibleEntityIds(result.tilesToRenderThisFrame);
    syncVisibility(*impl_->world, impl_->managedEntities, visibleIds);

    return TilesetUpdateResult{
        .tilesRendered = result.tilesToRenderThisFrame.size()
    };
}

} // namespace tiles3d
