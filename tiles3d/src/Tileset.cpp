//#define WIN32_LEAN_AND_MEAN
//#define NOMINMAX
//#define NOGDI
//
//#include "tiles3d/Tileset.hpp"
//
//#include <cmath>
//
//#include <glm/glm.hpp>
//
//#include <Cesium3DTilesSelection/Tileset.h>
//#include <Cesium3DTilesSelection/Tile.h>
//#include <Cesium3DTilesSelection/BoundingVolume.h>
//#include <Cesium3DTilesContent/registerAllTileContentTypes.h>
//#include <CesiumCurl/CurlAssetAccessor.h>
//#include <spdlog/spdlog.h>
//#include <spdlog/sinks/stdout_color_sinks.h>
//
//#undef near
//#undef far
//
//#include "renderer/Device.hpp"
//#include "core/ThreadPool.hpp"
//#include "engine/RenderResources.hpp"
//#include "engine/Coordinates.hpp"
//#include "tiles3d/detail/TaskProcessor.hpp"
//#include "tiles3d/detail/ResourcePreparer.hpp"
//
//namespace tiles3d
//{
//
//namespace
//{
//
//Cesium3DTilesSelection::ViewState to_view_state(const engine::View& view,
//    const core::Matrix4d& worldTransform)
//{
//    using namespace engine::coords;
//
//    // Transform view position to tileset local space, then to Z-up for Cesium.
//    // For now, we ignore the world transform and assume identity (tileset at origin).
//    // TODO: properly transform view into tileset's local space.
//    glm::dvec3 position = glm::dvec3(Y_UP_TO_Z_UP *
//        glm::dvec4(view.position, 1.0));
//
//    // Extract direction from rotation matrix
//    // Y-up convention: column 2 is -forward
//    glm::dvec3 forwardYup = -glm::normalize(glm::dvec3(view.rotation[2]));
//    glm::dvec3 upYup = glm::normalize(glm::dvec3(view.rotation[1]));
//
//    glm::dvec3 forwardZUp = glm::dvec3(Y_UP_TO_Z_UP *
//        glm::dvec4(forwardYup, 0.0));
//    glm::dvec3 upZUp = glm::dvec3(Y_UP_TO_Z_UP *
//        glm::dvec4(upYup, 0.0));
//
//    double verticalFov = 2.0 * std::atan(1.0 /
//        view.projection[1][1]);
//    double horizontalFov = 2.0 * std::atan(1.0 /
//        view.projection[0][0]);
//
//    return Cesium3DTilesSelection::ViewState(position, forwardZUp, upZUp,
//        glm::dvec2(view.viewport.width, view.viewport.height), horizontalFov,
//        verticalFov);
//}
//
//} // anonymous namespace
//
//struct Tileset::Impl
//{
//    std::unique_ptr<Cesium3DTilesSelection::Tileset> cesium;
//
//    // Root center in Y-up ECEF (cached when root loads).
//    glm::dvec3 rootCenterYUp{ 0.0 };
//    bool rootLoaded = false;
//
//    // Visible tiles from last update().
//    std::vector<VisibleTile> visibleTiles;
//
//#if TILES3D_ENABLE_METRICS
//    TilesetMetrics metrics_;
//#endif
//};
//
//Tileset::Tileset(const TilesetDesc& desc, renderer::Device& device,
//    core::ThreadPool& threadPool)
//    : impl_(std::make_unique<Impl>())
//{
//    Cesium3DTilesContent::registerAllTileContentTypes();
//
//    auto taskProcessor = std::make_shared<TaskProcessor>(threadPool);
//
//    auto logger = spdlog::stdout_color_mt("cesium");
//    logger->set_level(spdlog::level::trace);
//
//    Cesium3DTilesSelection::TilesetExternals externals{
//        .pAssetAccessor = std::make_shared<CesiumCurl::CurlAssetAccessor>(),
//        .pPrepareRendererResources = std::make_shared<ResourcePreparer>(device),
//        .asyncSystem = CesiumAsync::AsyncSystem(taskProcessor),
//        .pLogger = logger
//    };
//
//    Cesium3DTilesSelection::TilesetOptions options;
//    options.enableFogCulling = false;
//    options.enableFrustumCulling = true;
//    options.enableOcclusionCulling = false;
//    options.maximumScreenSpaceError = desc.maxScreenSpaceError;
//    options.preloadAncestors = true;
//    options.preloadSiblings = true;
//    options.maximumSimultaneousTileLoads = desc.maxSimultaneousLoads;
//    options.mainThreadLoadingTimeLimit = 5.0;
//    options.maximumCachedBytes = 512LL * 1024 * 1024;
//
//    // Create tileset from URI or Cesium ion
//    if (!desc.uri.empty())
//    {
//        impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
//            externals, desc.uri, options);
//    }
//    else if (desc.ion && desc.ion->assetId != 0)
//    {
//        impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
//            externals, desc.ion->assetId, desc.ion->accessToken,
//            options, desc.ion->apiUrl);
//    }
//    else
//    {
//        assert(false && "TilesetDesc must have either url or ion set");
//    }
//}
//
//Tileset::~Tileset() = default;
//
//bool Tileset::update(const core::Matrix4d& worldTransform,
//                     const engine::ViewGroups& viewGroups)
//{
//    impl_->cesium->getExternals().pAssetAccessor->tick();
//    impl_->cesium->loadTiles();
//
//    // Check if root just loaded this frame.
//    bool rootJustLoaded = false;
//    if (!impl_->rootLoaded)
//    {
//        if (auto* root = impl_->cesium->getRootTile())
//        {
//            using namespace engine::coords;
//
//            glm::dvec3 centerZUp = Cesium3DTilesSelection::
//                getBoundingVolumeCenter(root->getBoundingVolume());
//            impl_->rootCenterYUp = glm::dvec3(Z_UP_TO_Y_UP *
//                glm::dvec4(centerZUp, 1.0));
//
//            impl_->rootLoaded = true;
//            rootJustLoaded = true;
//        }
//    }
//
//    // Build view states from all views in all groups.
//    std::vector<Cesium3DTilesSelection::ViewState> viewStates;
//    for (size_t groupIdx = 0; groupIdx < viewGroups.groups.size(); ++groupIdx)
//    {
//        for (const auto& view : viewGroups.groups[groupIdx].views)
//        {
//            viewStates.push_back(to_view_state(view, worldTransform));
//        }
//    }
//
//    if (viewStates.empty())
//    {
//        impl_->visibleTiles.clear();
//        return rootJustLoaded;
//    }
//
//    Cesium3DTilesSelection::TilesetViewGroup& group =
//        impl_->cesium->getDefaultViewGroup();
//    const Cesium3DTilesSelection::ViewUpdateResult& result =
//        impl_->cesium->updateViewGroup(group, viewStates);
//
//    // Collect visible tiles with their render data.
//    impl_->visibleTiles.clear();
//
//    for (const auto& tile : result.tilesToRenderThisFrame)
//    {
//        if (auto* content = tile->getContent().getRenderContent())
//        {
//            if (auto* res = static_cast<TileResource*>(content->getRenderResources()))
//            {
//                for (const auto& primitive : res->primitives)
//                {
//                    // For now, visible in all groups (mask = all bits set).
//                    // TODO: per-group culling based on view frustums.
//                    uint32_t viewGroupMask = (1u << viewGroups.groups.size()) - 1;
//
//                    impl_->visibleTiles.push_back(VisibleTile{
//                        .vertexBuffer = &primitive.vertexBuffer,
//                        .count = primitive.count,
//                        .pointSpacingMeters = primitive.pointSpacingMeters,
//                        .localTransform = primitive.localTransform,
//                        .viewGroupMask = viewGroupMask
//                    });
//                }
//            }
//        }
//    }
//
//#if TILES3D_ENABLE_METRICS
//    impl_->metrics_ = TilesetMetrics{
//        .tilesRendered = result.tilesToRenderThisFrame.size(),
//        .tilesLoading = static_cast<size_t>(
//            result.workerThreadTileLoadQueueLength + result.mainThreadTileLoadQueueLength),
//        .tilesTotal = static_cast<size_t>(impl_->cesium->getNumberOfTilesLoaded())
//    };
//#endif
//
//    return rootJustLoaded;
//}
//
//std::span<const VisibleTile> Tileset::visibleTiles() const
//{
//    return impl_->visibleTiles;
//}
//
//glm::dvec3 Tileset::rootCenter() const
//{
//    return impl_->rootCenterYUp;
//}
//
//#if TILES3D_ENABLE_METRICS
//TilesetMetrics Tileset::metrics() const
//{
//    return impl_->metrics_;
//}
//#endif
//
//} // namespace tiles3d
