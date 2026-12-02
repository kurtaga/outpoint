#pragma once

#include <cstdint>

#include <glm/glm.hpp>

namespace engine
{

struct HighLowVec3Gpu
{
	// FIXME: (issue #11) changed this from from high/low floats to
	// integer whole and float fraction.
	// Metal's fast math may reorder float operations,
	// which breaks the high/low subtraction on macOS.
	// Integer subtraction can't be reordered.
	glm::ivec3 whole{ 0 };
	std::int32_t _pad0 = 0;
	glm::vec3 fraction{ 0.0f };
	float _pad1 = 0.0f;

	HighLowVec3Gpu() = default;

	explicit HighLowVec3Gpu(const glm::dvec3& value)
	: whole{ glm::ivec3(glm::floor(value)) },
	  fraction{ glm::vec3(value - glm::floor(value)) }
	{
	}
};
static_assert(sizeof(HighLowVec3Gpu) % 16 == 0);

} // namespace engine