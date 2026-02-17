#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "renderer/Viewport.hpp"

namespace engine
{

// Computed view data (position, rotation, projection, viewport).
// Produced by Extract from Transform + PerspectiveProjection + target dimensions.
struct RenderView
{
	glm::dvec3 position{ 0.0 };

	glm::mat3 rotationMatrix{ 1.0f };

	glm::mat4 projectionMatrix{ 1.0f };

	float nearPlane = 0.1f;
	float farPlane = 10000.0f;

	renderer::Viewport viewport;
};

// GPU uniform data for a view (std140 layout).
struct PerRenderView
{
	glm::mat4 viewMatrix{ 1.0f };
	glm::mat4 projectionMatrix{ 1.0f };
	glm::mat4 viewProjectionMatrix{ 1.0f };
	glm::mat4 inverseViewMatrix{ 1.0f };
	glm::mat4 inverseProjectionMatrix{ 1.0f };
	glm::mat4 inverseViewProjectionMatrix{ 1.0f };

	glm::vec3 position{ 0.0f };
	float _pad0 = 0.0f;
	glm::vec3 forward{ 0.0f, 0.0f, -1.0f };
	float _pad1 = 0.0f;
	glm::vec3 up{ 0.0f, 1.0f, 0.0f };
	float _pad2 = 0.0f;

	float nearPlane = 0.1f;
	float farPlane = 10000.0f;
	float _pad3[2] = { 0.0f };

	uint32_t width = 1;
	uint32_t height = 1;
	float _pad4[2] = { 0.0f };

	// Focal length in pixels.
	glm::vec2 focal{ 0.0f };
	float _pad5[2] = { 0.0f };
};
static_assert(sizeof(PerRenderView) % 16 == 0);

}