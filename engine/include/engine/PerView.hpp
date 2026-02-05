#pragma once

#include <cstdint>

#include <glm/glm.hpp>

namespace engine
{

struct PerView
{
	glm::mat4 viewMatrix{ 1.0f };
	glm::mat4 projectionMatrix{ 1.0f };
	glm::mat4 viewProjectionMatrix{ 1.0f };
	glm::mat4 inverseViewMatrix{ 1.0f };
	glm::mat4 inverseProjectionMatrix{ 1.0f };
	glm::mat4 inverseViewProjectionMatrix{ 1.0f };

	// This is non-relative position.
	// Relative would be (0, 0, 0).
	glm::vec3 position{ 0.0f };
	float _pad0 = 0.0f;
	glm::vec3 forward{ 0.0f, 0.0f, -1.0f };
	float _pad1 = 0.0f;
	glm::vec3 up{ 0.0f, 1.0f, 0.0f };
	float _pad2 = 0.0f;

	float near = 0.1f;
	float far = 10000.0f;
	float _pad3[2] = { 0.0f };

	uint32_t width = 1;
	uint32_t height = 1;
	float _pad4[2] = { 0.0f };

	// Focal length in pixels.
	// fx = proj[0][0] * width / 2
	// fy = proj[1][1] * height / 2
	glm::vec2 focal{ 0.0f };
	float _pad5[2] = { 0.0f };
};
static_assert(sizeof(PerView) % 16 == 0);

} // namespace engine
