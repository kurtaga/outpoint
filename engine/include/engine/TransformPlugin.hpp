#pragma once

#include <glm/glm.hpp>

namespace engine
{

// Main world transform (double precision for large worlds).
struct Transform
{
	glm::dmat4 matrix{ 1.0 };
};

// Render world transform (absolute world coordinates).
struct ExtractedTransform
{
	glm::mat4 worldMatrix{ 1.0f };
};

} // namespace engine