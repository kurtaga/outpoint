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

	struct RenderPassBindings : public PassBindings
	{
		std::vector<PassBinding> vertexBuffers;
		std::vector<PassBinding> colorAttachments;
		std::optional<PassBinding> depthAttachment;
	};

	class RenderPass : public Pass
	{
	public:
		friend class RenderPassBuilder;

		using Callback = std::function<void(wgpu::RenderPassEncoder&, rrc::Registry&)>;

		RenderPass(std::string name, const RenderPipeline& pipeline);

		RenderPass(std::string name);

		std::vector<wgpu::RenderPassColorAttachment>
			createColorAttachments(rrc::Registry& registry);

		std::optional<wgpu::RenderPassDepthStencilAttachment>
			createDepthAttachment(rrc::Registry& registry);

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) override;

		// Getters
		const Pipeline& pipeline() override { return pipeline_; }
		PassBindings& bindings() override { return bindings_; }

	private:
		RenderPipeline pipeline_;
		Callback callback_;

		std::vector<ColorAttachmentOps> colorOps_;
		std::optional<DepthAttachmentOps> depthOps_ = std::nullopt;

		RenderPassBindings bindings_;
	};
}