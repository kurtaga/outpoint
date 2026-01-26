#pragma once

namespace ecs
{

class World;

} // namespace ecs

namespace platform
{

class InputState;

} // namespace platform

// Systems operate on ECS world.
namespace engine::system
{

// Updates OrbitCameraController from input.
// Writes camera position to Transform.
void orbit_camera(ecs::World& world, const platform::InputState& input, float dt);

// Updates GlobeCameraController from input.
// Orbits around Earth center with radial up vector.
void globe_camera(ecs::World& world, const platform::InputState& input, float dt);

} // namespace engine::system
