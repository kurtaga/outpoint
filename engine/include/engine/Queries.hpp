#pragma once

// Query functions for extracting data from the ECS world.

#include <vector>

#include "ecs/Entity.hpp"
#include "engine/View.hpp"
#include "engine/DrawList.hpp"

namespace ecs { class World; }

namespace engine::query
{

// Builds View from camera entity.
[[nodiscard]] View view(ecs::World& world, ecs::Entity cameraEntity);

// Extracts all drawables visible from the given view.
// Computes camera-relative transforms.
[[nodiscard]] DrawList draw_list(ecs::World& world, const View& view);

// Gets all entities with Transform + Camera + ActiveCamera.
[[nodiscard]] std::vector<ecs::Entity> active_cameras(ecs::World& world);

// Builds and returns views for all active cameras.
[[nodiscard]] std::vector<View> active_views(ecs::World& world);

} // namespace engine::query
