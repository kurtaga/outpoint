#pragma once

#include <cstdint>

#include <glm/glm.hpp>

namespace engine
{

// Engine render primitives.

struct Point
{
	glm::vec3 position;
	uint32_t rgba8;  // 8 bits per channel, packed RGBA
};

} // namespace engine
