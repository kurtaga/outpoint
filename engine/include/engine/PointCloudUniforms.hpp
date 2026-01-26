#pragma once

#include <glm/glm.hpp>

namespace engine
{

struct PointCloudUniforms
{
	glm::mat4 worldMatrix{ 1.0f };

	float pointSpacingMeters = 1.0f;
	float _pad0 = 0.0f;
	float _pad1 = 0.0f;
	float _pad2 = 0.0f;
};
static_assert(sizeof(PointCloudUniforms) % 16 == 0);

} // namespace engine
