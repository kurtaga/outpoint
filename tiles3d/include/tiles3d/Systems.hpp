//#pragma once
//
//#include "ecs/Entity.hpp"
//#include "engine/SceneComponents.hpp"
//
//namespace ecs
//{
//
//class World;
//class Events;
//
//} // namespace ecs
//
//namespace core
//{
//
//class ThreadPool;
//
//} // namespace core
//
//namespace renderer
//{
//
//class Device;
//
//} // namespace renderer
//
//namespace engine
//{
//
//struct ViewGroups;
//
//} // namespace engine
//
//namespace tiles3d
//{
//
//struct TilesetDesc;
//
//namespace systems
//{
//
//// Creates a tileset entity with Transform + TilesetComponent.
//// The tileset is ready to receive updates via update().
//ecs::Entity spawn(ecs::World& sceneWorld, renderer::Device& device,
//    core::ThreadPool& threadPool, const TilesetDesc& desc,
//    const engine::Transform& initialTransform = engine::Transform{});
//
//// Updates cesium visibility for all tilesets in the scene.
//// Reads Transform component to position each tileset.
//// Fires TilesetRootLoaded event via events when a root tile first loads.
//void update(ecs::World& sceneWorld, ecs::Events& events,
//            const engine::ViewGroups& viewGroups);
//
//// Extracts visible tiles from all tilesets to renderWorld.
//// Creates VisiblePointCloud + VisibleInViewGroups entities for rendering.
//void extract(ecs::World& sceneWorld, ecs::World& renderWorld);
//
//} // namespace systems
//
//} // namespace tiles3d
