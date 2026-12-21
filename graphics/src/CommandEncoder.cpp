#include "graphics/CommandEncoder.hpp"

#include <utility>

#include "graphics/TracyWgpuProfiler.hpp"

namespace graphics
{

CommandEncoder::CommandEncoder(
	wgpu::CommandEncoder commandEncoder, TracyWgpuProfiler* profiler)
	: commandEncoder_(std::move(commandEncoder)), profiler_(profiler)
{
}

RenderPass CommandEncoder::beginRenderPass(
	const RenderPassDescriptor& descriptor)
{
	wgpu::RenderPassDescriptor wgpuDescriptor{
		.label = descriptor.label,
		.colorAttachmentCount = descriptor.colorAttachments.size(),
		.colorAttachments = descriptor.colorAttachments.begin(),
		.depthStencilAttachment =
			descriptor.depthAttachment ? &*descriptor.depthAttachment : nullptr,
	};

	return RenderPass{
#if defined OP_ENABLE_TRACY
		.zone =
			profiler_->beginRenderZone(commandEncoder_.Get(), wgpuDescriptor),
#endif // OP_ENABLE_TRACY
		.encoder = commandEncoder_.BeginRenderPass(&wgpuDescriptor),
	};
}

ComputePass CommandEncoder::beginComputePass(
	const ComputePassDescriptor& descriptor)
{
	wgpu::ComputePassDescriptor wgpuDescriptor{
		.label = descriptor.label,
	};

	return ComputePass{
#if defined OP_ENABLE_TRACY
		.zone =
			profiler_->beginComputeZone(commandEncoder_.Get(), wgpuDescriptor),
#endif // OP_ENABLE_TRACY
		.encoder = commandEncoder_.BeginComputePass(&wgpuDescriptor),
	};
}

void CommandEncoder::copyTextureToBuffer(
	const wgpu::TexelCopyTextureInfo& source,
	const wgpu::TexelCopyBufferInfo& destination,
	const wgpu::Extent3D& copySize)
{
	commandEncoder_.CopyTextureToBuffer(&source, &destination, &copySize);
}

void CommandEncoder::copyBuffer(wgpu::Buffer source,
	std::uint64_t sourceOffsetBytes, wgpu::Buffer destination,
	std::uint64_t destinationOffsetBytes, std::uint64_t sizeBytes)
{
	// Out-of-bounds will raise a Wgpu validation error.
	commandEncoder_.CopyBufferToBuffer(source, sourceOffsetBytes, destination,
		destinationOffsetBytes, sizeBytes);
}

void CommandEncoder::clearBuffer(
	wgpu::Buffer buffer, std::uint64_t offsetBytes, std::uint64_t sizeBytes)
{
	// Offset and size must be multiples of 4,
	// and the buffer needs CopyDst usage.
	// https://www.w3.org/TR/webgpu/#dom-gpucommandencoder-clearbuffer
	commandEncoder_.ClearBuffer(buffer, offsetBytes, sizeBytes);
}

void CommandEncoder::resolveQuerySet(const wgpu::QuerySet& querySet,
	std::uint32_t firstQuery, std::uint32_t queryCount,
	const wgpu::Buffer& destination, std::uint64_t destinationOffsetBytes)
{
	commandEncoder_.ResolveQuerySet(
		querySet, firstQuery, queryCount, destination, destinationOffsetBytes);
}

wgpu::CommandBuffer CommandEncoder::finish(
	const wgpu::CommandBufferDescriptor& descriptor)
{
	return commandEncoder_.Finish(&descriptor);
}

} // namespace graphics
