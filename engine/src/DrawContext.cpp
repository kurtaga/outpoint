#include "engine/DrawContext.hpp"

#include "graphics/GpuProfiler.hpp"

namespace engine
{

wgpu::RenderPassEncoder DrawContext::beginProfiledRenderPass(
	graphics::RenderPassDescriptor descriptor)
{
	// If graphics::GpuProfiler is not in context default to unprofiled pass.
	if (profiler && !descriptor.label.empty())
	{
		descriptor.timestampWrites = profiler->profilePass(descriptor.label);
	}

	return encoder.beginRenderPass(descriptor);
}

wgpu::ComputePassEncoder DrawContext::beginProfiledComputePass(
	graphics::ComputePassDescriptor descriptor)
{
	// If graphics::GpuProfiler is not in context default to unprofiled pass.
	if (profiler && !descriptor.label.empty())
	{
		descriptor.timestampWrites = profiler->profilePass(descriptor.label);
	}

	return encoder.beginComputePass(descriptor);
}

} // namespace engine
