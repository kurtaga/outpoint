#pragma once

#include <cstdint>

#include <glm/vec3.hpp>

namespace engine
{
	struct Point
	{
		glm::vec3 position;
		uint32_t rgba8; // 8 bits per channel packed RGBA
	};
}