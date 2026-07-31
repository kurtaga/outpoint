#pragma once

#include <initializer_list>
#include <optional>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

namespace graphics
{

struct RenderPassDescriptor
{
	std::string_view label;
	std::initializer_list<wgpu::RenderPassColorAttachment> colorAttachments;
	std::optional<wgpu::RenderPassDepthStencilAttachment> depthAttachment;
	std::optional<wgpu::PassTimestampWrites> timestampWrites;
};

struct ComputePassDescriptor
{
	std::string_view label;
	std::optional<wgpu::PassTimestampWrites> timestampWrites;
};

class CommandEncoder
{
public:
	CommandEncoder() = default;
	
	explicit CommandEncoder(wgpu::CommandEncoder commandEncoder);

	explicit operator wgpu::CommandEncoder&() noexcept
		{ return commandEncoder_; }

	[[nodiscard]] wgpu::RenderPassEncoder beginRenderPass(
		const RenderPassDescriptor& descriptor);

	[[nodiscard]] wgpu::ComputePassEncoder beginComputePass(
		const ComputePassDescriptor& descriptor);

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
};

} // namespace graphics