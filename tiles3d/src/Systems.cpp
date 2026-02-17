//#include "tiles3d/Systems.hpp"
//
//#include "ecs/World.hpp"
//#include "ecs/Events.hpp"
//#include "core/ThreadPool.hpp"
//#include "renderer/Device.hpp"
//#include "engine/SceneComponents.hpp"
//#include "engine/RenderResources.hpp"
//#include "engine/RenderComponents.hpp"
//#include "tiles3d/Tileset.hpp"
//#include "tiles3d/Components.hpp"
//
//namespace tiles3d::systems
//{
//
//ecs::Entity spawn(
//    ecs::World& sceneWorld,
//    renderer::Device& device,
//    core::ThreadPool& threadPool,
//    const TilesetDesc& desc,
//    const engine::Transform& initialTransform)
//{
//    auto entity = sceneWorld.create();
//
//    sceneWorld.emplace<engine::Transform>(entity, initialTransform);
//
//    auto tileset = std::make_shared<Tileset>(desc, device, threadPool);
//    sceneWorld.emplace<TilesetComponent>(entity, TilesetComponent{ .tileset = std::move(tileset) });
//
//    return entity;
//}
//
//void update(ecs::World& sceneWorld, ecs::Events& events,
//            const engine::ViewGroups& viewGroups)
//{
//    auto query = sceneWorld.view<engine::Transform, TilesetComponent>();
//
//    for (auto entity : query)
//    {
//        auto& transform = query.get<engine::Transform>(entity);
//        auto& comp = query.get<TilesetComponent>(entity);
//
//        // Pass world transform to tileset, let cesium do culling.
//        // Returns true if root just loaded this frame.
//        bool rootJustLoaded = comp.tileset->update(transform.matrix, viewGroups);
//
//        if (rootJustLoaded)
//        {
//            events.send<TilesetRootLoaded>(entity, comp.tileset->rootCenter());
//        }
//    }
//}
//
//void extract(ecs::World& sceneWorld, ecs::World& renderWorld)
//{
//    auto query = sceneWorld.view<engine::Transform, TilesetComponent>();
//
//    for (auto entity : query)
//    {
//        auto& transform = query.get<engine::Transform>(entity);
//        auto& comp = query.get<TilesetComponent>(entity);
//
//        for (const auto& tile : comp.tileset->visibleTiles())
//        {
//            // Combine entity transform with tile local transform.
//            core::Matrix4d worldMatrix = transform.matrix * tile.localTransform;
//
//            auto renderEntity = renderWorld.create();
//
//            // Set visibility mask.
//            engine::VisibleInViewGroups visible;
//            for (size_t i = 0; i < engine::VisibleInViewGroups::MAX_GROUPS; ++i)
//            {
//                if (tile.viewGroupMask & (1u << i))
//                {
//                    visible.groups.set(i);
//                }
//            }
//
//            renderWorld.emplace<engine::VisibleInViewGroups>(renderEntity, visible);
//            renderWorld.emplace<engine::VisiblePointCloud>(renderEntity,
//                engine::VisiblePointCloud{
//                    .vertexBuffer = tile.vertexBuffer,
//                    .count = tile.count,
//                    .pointSpacingMeters = tile.pointSpacingMeters,
//                    .worldMatrix = static_cast<core::Matrix4f>(worldMatrix)
//                });
//        }
//    }
//}
//
//} // namespace tiles3d::systems
