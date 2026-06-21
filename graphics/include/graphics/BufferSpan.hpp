#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>

namespace graphics
{

struct BufferSpan
{
	wgpu::Buffer& buffer;
	uint64_t offsetBytes = 0;
	uint64_t sizeBytes = 0;
};

} // namespace graphics
