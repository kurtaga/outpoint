#include "graphics/CommandEncoder.hpp"

#include <utility>

namespace graphics
{

CommandEncoder::CommandEncoder(wgpu::CommandEncoder encoder)
	: encoder_(std::move(encoder))
{
}

wgpu::RenderPassEncoder CommandEncoder::beginRenderPass(
	const RenderPassDescriptor& descriptor)
{
	const wgpu::RenderPassDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.colorAttachmentCount = descriptor.colorAttachments.size(),
		.colorAttachments = descriptor.colorAttachments.begin(),
		.depthStencilAttachment = descriptor.depthAttachment ?
			&*descriptor.depthAttachment :
			     nullptr,
		.timestampWrites = descriptor.timestampWrites ?
			&*descriptor.timestampWrites :
			     nullptr,
	};

	return encoder_.BeginRenderPass(&wgpuDescriptor);
}

wgpu::ComputePassEncoder CommandEncoder::beginComputePass(
	const ComputePassDescriptor& descriptor)
{
	const wgpu::ComputePassDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.timestampWrites = descriptor.timestampWrites ?
			&*descriptor.timestampWrites :
			     nullptr,
	};

	return encoder_.BeginComputePass(&wgpuDescriptor);
}

void CommandEncoder::copyBuffer(wgpu::Buffer source, uint64_t sourceOffsetBytes,
	wgpu::Buffer destination, uint64_t destinationOffsetBytes, uint64_t sizeBytes)
{
	// Out-of-bounds will raise a Wgpu validation error.
	encoder_.CopyBufferToBuffer(source, sourceOffsetBytes,
		destination, destinationOffsetBytes, sizeBytes);
}

void CommandEncoder::resolveQuerySet(const wgpu::QuerySet& querySet,
	uint32_t firstQuery, uint32_t queryCount,
	const wgpu::Buffer& destination, uint64_t destinationOffsetBytes)
{
	encoder_.ResolveQuerySet(querySet, firstQuery, queryCount,
		destination, destinationOffsetBytes);
}

wgpu::CommandBuffer CommandEncoder::finish(
	const wgpu::CommandBufferDescriptor& descriptor)
{
	return encoder_.Finish(&descriptor);
}

} // namespace graphics