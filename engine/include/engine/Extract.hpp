#pragma once

#include <vector>

#include "ecs/Entity.hpp"
#include "engine/View.hpp"
#include "engine/DrawList.hpp"

namespace ecs { class World; }

namespace engine::extract
{

// Build View from camera entity's Transform and Camera components.
[[nodiscard]] View view(ecs::World& world, ecs::Entity cameraEntity);

// Extract all drawables visible from the given view.
// TODO: Frustum culling against view frustum.
[[nodiscard]] DrawList drawList(ecs::World& world, const View& view);

// Get all camera entities (entities with Transform + Camera).
[[nodiscard]] std::vector<ecs::Entity> activeCameras(ecs::World& world);

} // namespace engine::extract
