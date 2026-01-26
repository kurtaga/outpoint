#pragma once

// System functions that operate on the ECS world.

namespace ecs { class World; }
namespace platform { class InputState; }

namespace engine::system
{

// Updates OrbitCameraController from input.
// Writes camera position to Transform.
// Rotation is stored in controller (yaw, pitch) and read during view extraction.
void orbit_camera(ecs::World& world, const platform::InputState& input, float dt);

} // namespace engine::system
