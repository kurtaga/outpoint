#pragma once

#include <vector>

#include "ecs/Entity.hpp"
#include "engine/View.hpp"
#include "engine/DrawList.hpp"

namespace ecs { class World; }

namespace engine::query
{

// Build View from camera entity's Transform + OrbitCameraController.
[[nodiscard]] View view(ecs::World& world, ecs::Entity cameraEntity);

// Extract all drawables visible from the given view.
// Computes camera-relative positions (Transform - view.position).
[[nodiscard]] DrawList drawList(ecs::World& world, const View& view);

// Get all entities with Transform + Camera + ActiveCamera.
[[nodiscard]] std::vector<ecs::Entity> activeCameras(ecs::World& world);

// Get views for all active cameras.
[[nodiscard]] std::vector<View> activeViews(ecs::World& world);

} // namespace engine::query
