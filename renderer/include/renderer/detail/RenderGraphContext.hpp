#pragma once

#include <array>
#include <optional>

#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderGraphResources.hpp"

namespace renderer
{

struct ColorAttachment
{
	RenderGraphResource handle;
	wgpu::Color clearColor = { 0.0f, 0.0f, 0.0f, 1.0f };
};

struct DepthAttachment
{
	RenderGraphResource handle;
	float clearDepth = 1.0f;
};

// Reusable pass Data for a standard 3D pass: one color + one depth target.
struct RenderTargets
{
	RenderGraphResource color;
	RenderGraphResource depth;
};

class RenderGraphContext
{
public:
	RenderGraphContext(RenderGraphResources& resources,
		wgpu::CommandEncoder& encoder)
			: resources_(resources), encoder_(encoder)
	{
	}

	wgpu::RenderPassEncoder beginRenderPass(
		std::initializer_list<ColorAttachment> colorAttachments,
		std::optional<DepthAttachment> depthAttachment = std::nullopt)
	{
		std::array<wgpu::RenderPassColorAttachment, 8> wgpuColorAttachments{};
		uint32_t colorAttachmentsCount = 0;
		for (const ColorAttachment& attachment : colorAttachments)
		{
			bool first = resources_.node(attachment.handle).version == 1;

			wgpuColorAttachments[colorAttachmentsCount++] =
				wgpu::RenderPassColorAttachment{
				.view = resources_
					.data<RenderGraphTexture>(attachment.handle).view,
				.loadOp = first ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load,
				.storeOp = wgpu::StoreOp::Store,
				.clearValue = attachment.clearColor
				};
		}

		wgpu::RenderPassDepthStencilAttachment wgpuDepthAttachment{};
		if (depthAttachment)
		{
			bool first = resources_.node(depthAttachment->handle).version == 1;

			wgpuDepthAttachment.view = resources_
				.data<RenderGraphTexture>(depthAttachment->handle).view;
			wgpuDepthAttachment.depthLoadOp = first ?
				wgpu::LoadOp::Clear :
				wgpu::LoadOp::Load;
			wgpuDepthAttachment.depthStoreOp = wgpu::StoreOp::Store;
			wgpuDepthAttachment.depthClearValue = depthAttachment->clearDepth;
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