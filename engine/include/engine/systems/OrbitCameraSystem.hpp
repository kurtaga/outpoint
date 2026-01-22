#pragma once

#include <string_view>

#include "ecs/System.hpp"

namespace engine
{

// Updates Camera + OrbitCameraController components from input.
// Requires resources: platform::InputState*, float* (deltaTime)
class OrbitCameraSystem : public ecs::System
{
public:
	void run(ecs::SystemContext& context) override;

	std::string_view name() const noexcept override { return "OrbitCameraSystem"; }
};

} // namespace engine
