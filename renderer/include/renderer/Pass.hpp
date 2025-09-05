#pragma once

#include <string>
#include <vector>
#include <functional>
#include <variant>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "rrc/Resource.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/Framebuffer.hpp"
#include "renderer/Pipeline.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
	struct ColorAttachmentOps
	{
		wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
		wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
		wgpu::Color clearColor = { 0, 0, 0, 1 };
	};

	struct DepthAttachmentOps
	{
		wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
		wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
		float clearDepth = 1.0f;
	};

	// Binding kind
	enum class Bind
	{
		Group,   // goes into wgpu::BindGroup
		Vertex, // goes into SetVertexBuffer
		Color,
		Depth
	};

	struct Binding
	{
		Bind kind;
		uint32_t slot;
		std::string name; // resource name
		std::type_index type; // resource type
	};

	class Pass
	{
	public:
		friend class PassBuilder;
		//friend class ComputePassBuilder;
		//friend class RenderPassBuilder;

		Pass(std::string name)
			: name_(std::move(name))
		{
		}

		virtual ~Pass() = default;

		virtual void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) = 0;

		wgpu::BindGroup createBindGroup(Device& device, rrc::Registry& registry)
		{
			std::vector<wgpu::BindGroupEntry> entries;
			for (auto& binding : bindings_)
			{
				if (binding.kind != Bind::BindGroup)
				{
					continue;
				}
				auto& base = registry.read(binding.name, binding.type);
				auto* bindable = dynamic_cast<resources::BufferGpu*>(&base);
				if (!bindable)
				{
					throw std::runtime_error("Unsupported type for automatic binding: "
						+ std::string(binding.type.name()));
				}
				entries.push_back({
					.binding = binding.slot,
					.buffer = bindable->buffer.handle(),
					.size = bindable->buffer.size()
					});
			}
			wgpu::BindGroupDescriptor bgDesc{};
			bgDesc.layout = pipeline().bindGroupLayout(0);
			bgDesc.entryCount = entries.size();
			bgDesc.entries = entries.data();

			return device.handle().CreateBindGroup(&bgDesc);
		}

		// Getters
		virtual const char* name() const { return name_.c_str(); }
		virtual const Pipeline& pipeline() = 0;


	protected:
		std::string name_;

		bool autoBind_ = true;
		std::vector<Binding> bindings_;
	};

	class ComputePass : public Pass
	{
	public:
		friend class ComputePassBuilder;

		using Callback = std::function<void(wgpu::ComputePassEncoder&, rrc::Registry&)>;

		ComputePass(std::string name, const ComputePipeline& pipeline)
			: Pass(std::move(name)), pipeline_(pipeline)
		{
		}

		ComputePass(std::string name)
			: Pass(std::move(name))
		{
		}

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) override
		{
			// Begin compute pass
			wgpu::ComputePassDescriptor passDesc{};
			wgpu::ComputePassEncoder passEncoder = encoder.BeginComputePass(&passDesc);

			passEncoder.SetPipeline(pipeline_.handle());

			// Automatic binding of resources
			if (autoBind_)
			{
				wgpu::BindGroup bindGroup = createBindGroup(device, registry);
				passEncoder.SetBindGroup(0, bindGroup);
			}

			callback_(passEncoder, registry);

			passEncoder.End();
		}

		const ComputePipeline& pipeline() override { return pipeline_; }

	private:
		ComputePipeline pipeline_;
		Callback callback_;
	};

	class RenderPass : public Pass
	{
	public:
		friend class RenderPassBuilder;

		using Callback = std::function<void(wgpu::RenderPassEncoder&, rrc::Registry&)>;

		RenderPass(std::string name, const RenderPipeline& pipeline)
			: Pass(std::move(name)), pipeline_(pipeline)
		{
		}

		RenderPass(std::string name)
			: Pass(std::move(name))
		{
		}

		std::vector<wgpu::RenderPassColorAttachment>
			createColorAttachments(rrc::Registry& registry)
		{
			std::vector<wgpu::RenderPassColorAttachment> result;

			for (auto& binding : bindings_)
			{
				if (binding.kind != Bind::Attachment)
				{
					continue;
				}
				auto& base = registry.read(binding.name, binding.type);
				auto* bindable = dynamic_cast<resources::TextureGpu*>(&base);
				if (!bindable)
				{
					throw std::runtime_error("Unsupported type for automatic binding: "
						+ std::string(binding.type.name()));
				}

				auto& ops = colorOps_[binding.slot];

				wgpu::RenderPassColorAttachment colorAttachment{};
				colorAttachment.view = bindable->view;
				colorAttachment.loadOp = ops.loadOp;
				colorAttachment.storeOp = ops.storeOp;
				colorAttachment.clearValue = ops.clearColor;

				result.push_back(colorAttachment);
			}

			return result;
		}

		std::optional<wgpu::RenderPassDepthStencilAttachment>
			createDepthAttachment(rrc::Registry& registry)
		{

			std::optional<wgpu::RenderPassDepthStencilAttachment> result = std::nullopt;

			for (auto& binding : bindings_)
			{
				if (binding.kind != Bind::DepthAttachment)
				{
					continue;
				}
				auto& base = registry.read(binding.name, binding.type);
				auto* bindable = dynamic_cast<resources::TextureGpu*>(&base);
				if (!bindable)
				{
					throw std::runtime_error("Unsupported type for automatic binding: "
						+ std::string(binding.type.name()));
				}

				if (depthOps_.has_value())
				{
					wgpu::RenderPassDepthStencilAttachment depthAttachment{};
					depthAttachment.view = bindable->view;
					depthAttachment.depthLoadOp = depthOps_->loadOp;
					depthAttachment.depthStoreOp = depthOps_->storeOp;
					depthAttachment.depthClearValue = depthOps_->clearDepth;
				}
			}

			return result;
		}

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) override
		{
			//auto framebuffer = registry.read<resources::Framebuffer>("framebuffer");

			auto colorAttachments = createColorAttachments(registry);
			auto depthAttachment = createDepthAttachment(registry);

			// Render pass descriptor
			wgpu::RenderPassDescriptor passDesc{};
			passDesc.colorAttachmentCount = static_cast<uint32_t>(colorAttachments.size());
			passDesc.colorAttachments = colorAttachments.data();
			passDesc.depthStencilAttachment = nullptr;
			//passDesc.depthStencilAttachment = depthAttachment ? &*depthAttachment : nullptr;

			wgpu::RenderPassEncoder passEncoder = encoder.BeginRenderPass(&passDesc);

			passEncoder.SetPipeline(pipeline_.handle());

			// Automatic binding of resources
			{
				wgpu::BindGroup bindGroup = createBindGroup(device, registry);
				passEncoder.SetBindGroup(0, bindGroup);

				for (auto& vb : bindings_) {
					if (vb.kind != Bind::VertexBuffer)
					{
						continue;
					}
					auto& base = registry.read(vb.name, vb.type);
					auto* vbuffer = dynamic_cast<resources::BufferGpu*>(&base);
					if (!vbuffer) {
						throw std::runtime_error("Unsupported type for vertex binding: "
							+ std::string(vb.type.name()));
					}
					passEncoder.SetVertexBuffer(vb.slot, vbuffer->buffer.handle());
				}
			}

			callback_(passEncoder, registry);

			passEncoder.End();
		}

		const Pipeline& pipeline() override { return pipeline_; }

	private:
		RenderPipeline pipeline_;
		Callback callback_;

		std::vector<ColorAttachmentOps> colorOps_;
		std::optional<DepthAttachmentOps> depthOps_ = std::nullopt;
	};
}
