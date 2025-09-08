#include "renderer/RenderPass.hpp"

#include <webgpu/webgpu_cpp.h>

#include <string>

#include "rc/r/BufferGpu.hpp"
#include "rc/r/TextureGpu.hpp"
#include "renderer/RenderPipeline.hpp"


namespace renderer
{
	RenderPass::RenderPass(std::string name, const RenderPipeline& pipeline)
		: Pass(std::move(name)), pipeline_(pipeline)
	{
	}

	RenderPass::RenderPass(std::string name)
		: Pass(std::move(name))
	{
	}

	std::vector<wgpu::RenderPassColorAttachment>
		RenderPass::createColorAttachments(rrc::Registry& registry)
	{
		std::vector<wgpu::RenderPassColorAttachment> colorAttachments;

		for (auto& binding : bindings_.colorAttachments)
		{
			auto& base = registry.get(binding.resourceId.name, binding.resourceId.type);
			auto* bindable = dynamic_cast<rc::TextureGpu*>(&base);
			if (!bindable)
			{
				throw std::runtime_error("Unsupported type for automatic binding: "
					+ std::string(binding.resourceId.type.name()));
			}

			auto& ops = colorOps_[binding.index];

			wgpu::RenderPassColorAttachment colorAttachment{};
			colorAttachment.view = bindable->texture.view();
			colorAttachment.loadOp = ops.loadOp;
			colorAttachment.storeOp = ops.storeOp;
			colorAttachment.clearValue = ops.clearColor;

			colorAttachments.push_back(colorAttachment);
		}

		return colorAttachments;
	}

	std::optional<wgpu::RenderPassDepthStencilAttachment>
		RenderPass::createDepthAttachment(rrc::Registry& registry)
	{

		if (!bindings_.depthAttachment.has_value())
		{
			return std::nullopt;
		}

		auto& binding = bindings_.depthAttachment.value();

		wgpu::RenderPassDepthStencilAttachment depthAttachment{};

		auto& base = registry.get(binding.resourceId.name, binding.resourceId.type);
		auto* bindable = dynamic_cast<rc::TextureGpu*>(&base);
		if (!bindable)
		{
			throw std::runtime_error("Unsupported type for automatic binding: "
				+ std::string(binding.resourceId.type.name()));
		}

		if (depthOps_.has_value())
		{
			depthAttachment.view = bindable->texture.view();
			depthAttachment.depthLoadOp = depthOps_->loadOp;
			depthAttachment.depthStoreOp = depthOps_->storeOp;
			depthAttachment.depthClearValue = depthOps_->clearDepth;
		}

		return depthAttachment;
	}

	void RenderPass::execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry)
	{
		auto colorAttachments = createColorAttachments(registry);
		auto depthAttachment = createDepthAttachment(registry);

		// Render pass descriptor
		wgpu::RenderPassDescriptor passDesc{};
		passDesc.colorAttachmentCount = static_cast<uint32_t>(colorAttachments.size());
		passDesc.colorAttachments = colorAttachments.data();
		passDesc.depthStencilAttachment = depthAttachment ? &*depthAttachment : nullptr;

		wgpu::RenderPassEncoder passEncoder = encoder.BeginRenderPass(&passDesc);

		passEncoder.SetPipeline(pipeline_.handle());

		// Automatic binding of resources
		{
			// Bind groups
			std::vector<wgpu::BindGroup> bindGroups = createBindGroups(device, registry);
			for (uint32_t groupIndex = 0; groupIndex < bindGroups.size(); groupIndex++)
			{
				if (bindGroups[groupIndex]) // skip empty
				{
					passEncoder.SetBindGroup(groupIndex, bindGroups[groupIndex]);
				}
			}

			// Vertex buffers
			for (auto& vertexBuffer : bindings_.vertexBuffers)
			{
				auto& base = registry.get(vertexBuffer.resourceId.name, vertexBuffer.resourceId.type);
				auto* bindable = dynamic_cast<rc::BufferGpu*>(&base);

				if (!bindable)
				{
					throw std::runtime_error("Unsupported type for vertex binding: "
						+ std::string(vertexBuffer.resourceId.type.name()));
				}

				passEncoder.SetVertexBuffer(vertexBuffer.index, bindable->buffer.handle());
			}
		}

		callback_(passEncoder, registry);

		passEncoder.End();
	}
}