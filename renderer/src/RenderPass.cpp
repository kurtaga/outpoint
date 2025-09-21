//#include "renderer/RenderPass.hpp"
//
//#include <webgpu/webgpu_cpp.h>
//
//#include <string>
//
//#include "rc/r/BufferGpu.hpp"
//#include "rc/r/TextureGpu.hpp"
//#include "renderer/RenderPipeline.hpp"
//
//namespace renderer
//{
//	RenderPass::RenderPass(std::string name)
//		: Pass(std::move(name))
//	{
//	}
//
//	std::vector<wgpu::RenderPassColorAttachment>
//		RenderPass::createColorAttachments(rrc::Registry& registry)
//	{
//		std::vector<wgpu::RenderPassColorAttachment> colorAttachments;
//
//		for (auto& attachment : colorAttachments_)
//		{
//			/*auto& base = registry.get(attachment.resourceId.name, attachment.resourceId.type);
//			auto* casted = dynamic_cast<rc::TextureGpu*>(&base);
//			if (!casted)
//			{
//				throw std::runtime_error("Unsupported type for automatic binding: "
//					+ std::string(attachment.resourceId.type.name()));
//			}
//
//			auto& ops = attachment.ops;
//
//			wgpu::RenderPassColorAttachment colorAttachment{};
//			colorAttachment.view = casted->texture.view();
//			colorAttachment.loadOp = ops.loadOp;
//			colorAttachment.storeOp = ops.storeOp;
//			colorAttachment.clearValue = ops.clear;
//
//			colorAttachments.push_back(colorAttachment);*/
//		}
//
//		return colorAttachments;
//	}
//
//	std::optional<wgpu::RenderPassDepthStencilAttachment>
//		RenderPass::createDepthAttachment(rrc::Registry& registry)
//	{
//
//		if (!depthAttachment_.has_value())
//		{
//			return std::nullopt;
//		}
//
//		auto& attachment = depthAttachment_.value();
//
//		auto& base = registry.get(attachment.resourceId.name, attachment.resourceId.type);
//		auto* casted = dynamic_cast<rc::TextureGpu*>(&base);
//		if (!casted)
//		{
//			throw std::runtime_error("Unsupported type for attachment: "
//				+ std::string(attachment.resourceId.type.name()));
//		}
//
//		auto& ops = attachment.ops;
//
//		wgpu::RenderPassDepthStencilAttachment depthAttachment{};
//		depthAttachment.view = casted->texture.view();
//		depthAttachment.depthLoadOp = ops.loadOp;
//		depthAttachment.depthStoreOp = ops.storeOp;
//		depthAttachment.depthClearValue = ops.clear;
//		
//
//		return depthAttachment;
//	}
//
//	void RenderPass::prepare(wgpu::RenderPassEncoder passEncoder, Device& device)
//	{
//		auto& pipeline = device.pipelineCache().acquire(pipelineDescriptor());
//
//		// Bind groups
//		// TODO: currently duplicate code as in ComputePass prepare()
//		size_t groupSize = bindings_.size();
//		for (size_t groupIndex = 0; groupIndex < groupSize; groupIndex++)
//		{
//			auto& group = bindings_[groupIndex];
//			if (group.empty())
//			{
//				continue;
//			}
//
//			std::vector<wgpu::BindGroupEntry> entries;
//			std::vector<uint32_t> dynamicOffsets;
//			for (auto& entry : group)
//			{
//				entries.push_back({
//					.binding = entry.index,
//					.buffer = entry.buffer.handle(),
//					.offset = 0,
//					.size = entry.dynamic ? entry.stride : entry.buffer.size()
//					});
//
//				if (entry.dynamic)
//				{
//					dynamicOffsets.push_back(entry.offset);
//				}
//			}
//
//			wgpu::BindGroupDescriptor desc{};
//			desc.layout = pipeline.bindGroupLayout(groupIndex);
//			desc.entryCount = static_cast<uint32_t>(entries.size());
//			desc.entries = entries.data();
//
//			wgpu::BindGroup bindGroup = device.handle().CreateBindGroup(&desc);
//
//			// Confusing, but each dynamic element has its own offset, we get them by index then
//			// If there is no dynamic offsets then size() is 0 and data is empty,
//			// essentially the same as calling: SetBindGroup(groupIndex, bindGroup)
//			passEncoder.SetBindGroup(groupIndex, bindGroup, dynamicOffsets.size(), dynamicOffsets.data());
//		}
//
//		// Vertex buffers
//		for (auto& vertexBuffer : vertexBuffers_)
//		{
//			passEncoder.SetVertexBuffer(vertexBuffer.index, vertexBuffer.buffer.handle());
//		}
//	}
//
//	void RenderPass::execute(Device& device, wgpu::CommandEncoder& encoder,
//		rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer& frameBuffer)
//	{
//		auto colorAttachments = createColorAttachments(registry);
//		auto depthAttachment = createDepthAttachment(registry);
//
//		// Render pass descriptor
//		wgpu::RenderPassDescriptor passDesc{};
//		passDesc.colorAttachmentCount = static_cast<uint32_t>(colorAttachments.size());
//		passDesc.colorAttachments = colorAttachments.data();
//		passDesc.depthStencilAttachment = depthAttachment ? &*depthAttachment : nullptr;
//
//		wgpu::RenderPassEncoder passEncoder = encoder.BeginRenderPass(&passDesc);
//		passEncoder.SetLabel(name_.c_str());
//
//		RenderPipeline& pipeline = device.pipelineCache().acquire(pipelineDescriptor_);
//		passEncoder.SetPipeline(pipeline.handle());
//
//		callback_(*this, passEncoder, registry, frameInput, frameBuffer);
//
//		passEncoder.End();
//	}
//}