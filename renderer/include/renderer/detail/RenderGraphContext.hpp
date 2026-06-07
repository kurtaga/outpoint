#pragma once

#include <array>
#include <optional>

#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderGraphResources.hpp"

namespace renderer
{

class RenderGraphContext
{
public:
	RenderGraphContext(RenderGraphResources& resources,
		wgpu::CommandEncoder& encoder)
			: resources_(resources), encoder_(encoder)
	{
	}

	wgpu::RenderPassEncoder beginRenderPass(
		std::initializer_list<RenderGraphResource> colorAttachments,
		std::optional<RenderGraphResource> depthAttachment = std::nullopt)
	{
		std::array<wgpu::RenderPassColorAttachment, 8> wgpuColorAttachments{};
		uint32_t colorAttachmentsCount = 0;
		for (RenderGraphResource handle : colorAttachments)
		{
			RenderGraphTexture& texture =
				resources_.data<RenderGraphTexture>(handle);
			bool first = resources_.node(handle).version == 1;

			wgpuColorAttachments[colorAttachmentsCount++] =
				wgpu::RenderPassColorAttachment{
				.view = texture.view,
				.loadOp = first ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load,
				.storeOp = wgpu::StoreOp::Store,
				.clearValue = texture.clearColor
				};
		}

		wgpu::RenderPassDepthStencilAttachment wgpuDepthAttachment{};
		if (depthAttachment)
		{
			RenderGraphTexture& texture =
				resources_.data<RenderGraphTexture>(*depthAttachment);
			bool first = resources_.node(*depthAttachment).version == 1;

			wgpuDepthAttachment.view = texture.view;
			wgpuDepthAttachment.depthLoadOp = first ?
				wgpu::LoadOp::Clear :
				wgpu::LoadOp::Load;
			wgpuDepthAttachment.depthStoreOp = wgpu::StoreOp::Store;
			wgpuDepthAttachment.depthClearValue = texture.clearDepth;
		}

		wgpu::RenderPassDescriptor desc{
			.colorAttachmentCount   = colorAttachmentsCount,
			.colorAttachments       = wgpuColorAttachments.data(),
			.depthStencilAttachment = depthAttachment ?
				&wgpuDepthAttachment :
				nullptr
		};

		return encoder_.BeginRenderPass(&desc);
	}

	// Getters.
	RenderGraphResources& resources() { return resources_;}
	wgpu::CommandEncoder& encoder() { return encoder_; }

private:
	RenderGraphResources& resources_;
	wgpu::CommandEncoder& encoder_;
};

} // namespace renderer