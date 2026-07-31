#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>

#include "graphics/CommandEncoder.hpp"

namespace graphics
{

class GpuProfiler;

} // namespace graphics

namespace engine
{

struct DrawContext
{
	// NOTE: to begin an unprofiled pass, reach into encoder.
	graphics::CommandEncoder encoder;
	graphics::GpuProfiler* profiler = nullptr;
	std::uint64_t frameIndex = 0;

	wgpu::RenderPassEncoder beginProfiledRenderPass(
		graphics::RenderPassDescriptor descriptor);

	wgpu::ComputePassEncoder beginProfiledComputePass(
		graphics::ComputePassDescriptor descriptor);
};

} // namespace engine
