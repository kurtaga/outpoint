#pragma once

#include <initializer_list>
#include <optional>
#include <string_view>

#include <webgpu/webgpu_cpp.h>
#include <tracy/TracyWebGPU.hpp>

namespace graphics
{

class TracyWgpuProfiler;

struct RenderPassDescriptor
{
	std::string_view label;
	std::initializer_list<wgpu::RenderPassColorAttachment> colorAttachments;
	std::optional<wgpu::RenderPassDepthStencilAttachment> depthAttachment;
};

struct RenderPass
{
#if defined OP_ENABLE_TRACY
	tracy::WebGPUZoneScope zone;
#endif // OP_ENABLE_TRACY
	wgpu::RenderPassEncoder encoder;
};

struct ComputePassDescriptor
{
	std::string_view label;
};

struct ComputePass
{
#if defined OP_ENABLE_TRACY
	tracy::WebGPUZoneScope zone;
#endif // OP_ENABLE_TRACY
	wgpu::ComputePassEncoder encoder;
};

class CommandEncoder
{
public:
	CommandEncoder() = default;
	
	explicit CommandEncoder(wgpu::CommandEncoder commandEncoder,
		TracyWgpuProfiler* profiler = nullptr);

	explicit operator wgpu::CommandEncoder&() noexcept
		{ return commandEncoder_; }

	[[nodiscard]] RenderPass beginRenderPass(
		const RenderPassDescriptor& descriptor);

	[[nodiscard]] ComputePass beginComputePass(
		const ComputePassDescriptor& descriptor);

	void copyTextureToBuffer(const wgpu::TexelCopyTextureInfo& source,
		const wgpu::TexelCopyBufferInfo& destination,
		const wgpu::Extent3D& copySize) const;

	void copyBuffer(wgpu::Buffer source, std::uint64_t sourceOffsetBytes,
		wgpu::Buffer destination, std::uint64_t destinationOffsetBytes,
		std::uint64_t sizeBytes) const;

	void resolveQuerySet(const wgpu::QuerySet& querySet,
		std::uint32_t firstQuery, std::uint32_t queryCount,
		const wgpu::Buffer& destination,
		std::uint64_t destinationOffsetBytes = 0) const;

	[[nodiscard]] wgpu::CommandBuffer finish(
		const wgpu::CommandBufferDescriptor& descriptor);

private:
	wgpu::CommandEncoder commandEncoder_;
	TracyWgpuProfiler* profiler_ = nullptr;
};

} // namespace graphics