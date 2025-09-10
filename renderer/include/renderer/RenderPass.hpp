#pragma once

#include "renderer/Pass.hpp"

#include <string>
#include <vector>
#include <optional>
#include <functional>

#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderPipeline.hpp"

namespace renderer
{
	using VertexBinding = Binding;

	using ColorBinding = Binding;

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
		ColorBinding binding;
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

		using Callback = std::function<void(wgpu::RenderPassEncoder&, rrc::Registry&)>;

		RenderPass(std::string name, const RenderPipeline& pipeline);

		RenderPass(std::string name);

		std::vector<wgpu::RenderPassColorAttachment>
			createColorAttachments(rrc::Registry& registry);

		std::optional<wgpu::RenderPassDepthStencilAttachment>
			createDepthAttachment(rrc::Registry& registry);

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) override;

		void build(Device& device) override;

		// Getters
		PipelineDesc& pipelineDescriptor() override { return pipelineDescriptor_; }
		const Pipeline& pipeline() override { return pipeline_; }

	private:
		RenderPipelineDesc pipelineDescriptor_;
		RenderPipeline pipeline_;

		Callback callback_;

		std::vector<Binding> vertexBuffers_;
		std::vector<ColorAttachment> colorAttachments_;
		std::optional<DepthAttachment> depthAttachment_;
	};
}