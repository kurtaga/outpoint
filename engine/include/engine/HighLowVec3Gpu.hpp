#pragma once

#include <glm/glm.hpp>

namespace engine
{

struct HighLowVec3Gpu
{
	glm::vec3 high{ 0.0f };
	float _pad0 = 0.0f;
	glm::vec3 low{ 0.0f };
	float _pad1 = 0.0f;

	HighLowVec3Gpu() = default;

	explicit HighLowVec3Gpu(const glm::dvec3& value)
	: high{ glm::vec3(value) }, low{ glm::vec3(value - glm::dvec3(high)) }
	{
	}
};
static_assert(sizeof(HighLowVec3Gpu) % 16 == 0);

} // namespace engine