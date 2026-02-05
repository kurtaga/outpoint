#pragma once

#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace engine
{

// Engine render primitives.

struct Point
{
	glm::vec3 position;
	uint32_t rgba8;  // 8 bits per channel, packed RGBA
};


struct Gaussian
{
	glm::vec3 position;
	float _pad0;
	glm::vec3 scale;
	float _pad1;
	glm::quat rotation;
	uint32_t sh_dc; // packed color
	float opacity = 0.0;
	float _pad2;
	float _pad3;
};

} // namespace engine
