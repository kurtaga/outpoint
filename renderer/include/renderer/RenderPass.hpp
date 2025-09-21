#pragma once

#include "renderer/Pass.hpp"

#include <string>
#include <vector>
#include <optional>
#include <functional>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Texture.hpp"
#include "renderer/RenderPipeline.hpp"
#include "core/FrameBuffer.hpp"
#include "core/FrameInput.hpp"

namespace renderer
{
	struct VertexBuffer
	{
		uint32_t index;
		Buffer buffer;
	};

	struct ColorAttachmentOps
	{
		wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
		wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
		wgpu::Color clear = { 0.0f, 0.0f, 0.0f, 1.0f };
	};

	struct DepthAttachmentOps
	{
		wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
		wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
		float clear = 1.0f;
	};

	struct ColorAttachment
	{
		uint32_t index;
		ResourceId resourceId;
		ColorAttachmentOps ops;
	};

	struct DepthAttachment
	{
		ResourceId resourceId;
		DepthAttachmentOps ops;
	};

	class RenderPass : public Pass
	{
	public:
		friend class RenderPassBuilder;
		friend class RenderGraph;

		using Callback = std::function<void(RenderPass& pass, wgpu::RenderPassEncoder&,
			rrc::Registry&, core::FrameInput&, core::FrameBuffer&)>;

		RenderPass(std::string name);

		std::vector<wgpu::RenderPassColorAttachment>
			createColorAttachments(rrc::Registry& registry);

		std::optional<wgpu::RenderPassDepthStencilAttachment>
			createDepthAttachment(rrc::Registry& registry);

		// Bind vertex buffer
		void vertex(uint32_t index, Buffer buffer)
		{
			VertexBuffer vertex{ index, buffer };

			if (index >= vertexBuffers_.size())
			{
				vertexBuffers_.resize(index + 1);
			}

			vertexBuffers_[index] = vertex;
		}

		void prepare(wgpu::RenderPassEncoder passEncoder, Device& device);

		void execute(Device& device, wgpu::CommandEncoder& encoder,
			rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer& frameBuffer) override;

		// Getters
		RenderPipelineDesc& pipelineDescriptor() override { return pipelineDescriptor_; }

	private:
		RenderPipelineDesc pipelineDescriptor_;

		Callback callback_;

		std::vector<VertexBuffer> vertexBuffers_;
		std::vector<ColorAttachment> colorAttachments_;
		std::optional<DepthAttachment> depthAttachment_;
	};
}