#pragma once

#include <initializer_list>
#include <optional>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

#include "graphics/BufferSpan.hpp"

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

	void copyBuffer(const BufferSpan& source,
		const wgpu::Buffer& destination, uint64_t destinationOffsetBytes = 0);

	void resolveQuerySet(const wgpu::QuerySet& querySet,
		uint32_t firstQuery, uint32_t queryCount,
		const wgpu::Buffer& destination, uint64_t destinationOffsetBytes = 0);

	[[nodiscard]] wgpu::CommandBuffer finish(
		const wgpu::CommandBufferDescriptor& descriptor);

private:
	wgpu::CommandEncoder encoder_;
};

} // namespace graphics