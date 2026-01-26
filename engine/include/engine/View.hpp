#pragma once

#include <glm/glm.hpp>

#include "core/Rect.hpp"
#include "core/Frustum.hpp"

namespace engine
{

struct View
{
	glm::dvec3 position{ 0.0 };

	glm::mat3 rotation{ 1.0f };

	glm::mat4 projection{ 1.0f };

	core::Rect viewport;

	core::Frustum frustum;

	float near = 0.1f;
	float far = 10000.0f;
};

} // namespace engine
