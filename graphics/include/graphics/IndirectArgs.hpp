#pragma once

#include <cstdint>

namespace graphics
{

struct DrawIndirectArgs
{
	uint32_t vertexCount = 0;
	uint32_t instanceCount = 0;
	uint32_t firstVertex = 0;
	uint32_t firstInstance = 0;
};

struct DispatchIndirectArgs
{
	uint32_t workgroupCountX = 0;
	uint32_t workgroupCountY = 1;
	uint32_t workgroupCountZ = 1;
};

} // namespace graphics