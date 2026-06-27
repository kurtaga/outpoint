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
	
	explicit CommandEncoder(wgpu::CommandEncoder encoder);

	explicit operator wgpu::CommandEncoder&() noexcept { return encoder_; }

	[[nodiscard]] wgpu::RenderPassEncoder beginRenderPass(
		const RenderPassDescriptor& descriptor);

	[[nodiscard]] wgpu::ComputePassEncoder beginComputePass(
		const ComputePassDescriptor& descriptor);

	void copyBuffer(wgpu::Buffer source, uint64_t sourceOffsetBytes,
		wgpu::Buffer destination, uint64_t destinationOffsetBytes,
		uint64_t sizeBytes);

	void resolveQuerySet(const wgpu::QuerySet& querySet,
		uint32_t firstQuery, uint32_t queryCount,
		const wgpu::Buffer& destination, uint64_t destinationOffsetBytes = 0);

	[[nodiscard]] wgpu::CommandBuffer finish(
		const wgpu::CommandBufferDescriptor& descriptor);

private:
	wgpu::CommandEncoder encoder_;
};

} // namespace graphics