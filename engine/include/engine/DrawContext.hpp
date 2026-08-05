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
	// NOTE: distinct from engine::FrameCount in Main world.
	// Unifying the two would force the render and main worlds
	// to always run equally.
	std::uint64_t drawFrameCount = 0;

	wgpu::RenderPassEncoder beginProfiledRenderPass(
		graphics::RenderPassDescriptor descriptor);

	wgpu::ComputePassEncoder beginProfiledComputePass(
		graphics::ComputePassDescriptor descriptor);
};

} // namespace engine