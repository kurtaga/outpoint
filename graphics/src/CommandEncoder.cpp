#include "graphics/CommandEncoder.hpp"

#include <utility>

namespace graphics
{

CommandEncoder::CommandEncoder(wgpu::CommandEncoder commandEncoder)
	: commandEncoder_(std::move(commandEncoder))
{
}

wgpu::RenderPassEncoder CommandEncoder::beginRenderPass(
	const RenderPassDescriptor& descriptor)
{
	const wgpu::RenderPassDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.colorAttachmentCount = descriptor.colorAttachments.size(),
		.colorAttachments = descriptor.colorAttachments.begin(),
		.depthStencilAttachment = descriptor.depthAttachment
		? &*descriptor.depthAttachment
		: nullptr,
		.timestampWrites = descriptor.timestampWrites
		? &*descriptor.timestampWrites
		: nullptr,
	};

	return commandEncoder_.BeginRenderPass(&wgpuDescriptor);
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

	return commandEncoder_.BeginComputePass(&wgpuDescriptor);
}

void CommandEncoder::copyBuffer(wgpu::Buffer source,
	std::uint64_t sourceOffsetBytes, wgpu::Buffer destination,
	std::uint64_t destinationOffsetBytes, std::uint64_t sizeBytes) const
{
	// Out-of-bounds will raise a Wgpu validation error.
	commandEncoder_.CopyBufferToBuffer(source, sourceOffsetBytes,
		destination, destinationOffsetBytes, sizeBytes);
}

void CommandEncoder::resolveQuerySet(const wgpu::QuerySet& querySet,
	std::uint32_t firstQuery, std::uint32_t queryCount,
	const wgpu::Buffer& destination, std::uint64_t destinationOffsetBytes) const
{
	commandEncoder_.ResolveQuerySet(querySet, firstQuery, queryCount,
		destination, destinationOffsetBytes);
}

wgpu::CommandBuffer CommandEncoder::finish(
	const wgpu::CommandBufferDescriptor& descriptor)
{
	return commandEncoder_.Finish(&descriptor);
}

} // namespace graphics