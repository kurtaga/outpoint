#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "core/Rect.hpp"
#include "core/Frustum.hpp"

namespace engine
{

// Computed view data for rendering.
struct View
{
	glm::vec3 position{ 0.0f };

	glm::mat4 view{ 1.0f };
	glm::mat4 projection{ 1.0f };
	glm::mat4 viewProjection{ 1.0f };

	core::Frustum frustum;

	core::Rect viewport;
};

} // namespace engine
