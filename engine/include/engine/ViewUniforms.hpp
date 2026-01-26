#pragma once

#include <cstdint>

#include <glm/glm.hpp>

namespace engine
{

struct ViewUniforms
{
	glm::mat4 viewMatrix{ 1.0f };
	glm::mat4 projectionMatrix{ 1.0f };
	glm::mat4 viewProjectionMatrix{ 1.0f };
	glm::mat4 inverseViewMatrix{ 1.0f };
	glm::mat4 inverseProjectionMatrix{ 1.0f };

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
	float _pad3 = 0.0f;
	float _pad4 = 0.0f;

	uint32_t width = 1;
	uint32_t height = 1;
	uint32_t _pad5 = 0;
	uint32_t _pad6 = 0;
};
static_assert(sizeof(ViewUniforms) % 16 == 0);


} // namespace engine
