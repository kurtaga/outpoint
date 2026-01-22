#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "core/Rect.hpp"

namespace engine
{

// Camera projection and viewport settings.
struct Camera
{
	core::Rect viewport{ 0, 0, 1, 1 };

	float verticalFov = glm::radians(60.0f);

	float near = 0.1f;
	float far = 10000.0f;
};

// Tag component marking the active camera for rendering.
struct ActiveCamera {};

} // namespace engine
