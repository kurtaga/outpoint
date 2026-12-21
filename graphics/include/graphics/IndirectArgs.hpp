#pragma once

#include <cstdint>

namespace graphics
{

struct DrawIndirectArgsGpu
{
	std::uint32_t vertexCount = 0;
	std::uint32_t instanceCount = 0;
	std::uint32_t firstVertex = 0;
	std::uint32_t firstInstance = 0;
};

struct DispatchIndirectArgsGpu
{
	std::uint32_t workgroupCountX = 0;
	std::uint32_t workgroupCountY = 1;
	std::uint32_t workgroupCountZ = 1;
};

} // namespace graphics
