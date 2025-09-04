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

	struct Binding
	{
		uint32_t binding;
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
				auto& base = registry.read(binding.name, binding.type);
				auto* bindable = dynamic_cast<resources::BufferGpu*>(&base);
				if (!bindable)
				{
					throw std::runtime_error("Unsupported type for automatic binding: "
						+ std::string(binding.type.name()));
				}
				entries.push_back({
					.binding = binding.binding,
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

		// Setters
		virtual void pipeline(const Pipeline& pipeline) = 0;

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

		void pipeline(const Pipeline& pipeline) override
		{
			pipeline_ = static_cast<const ComputePipeline&>(pipeline);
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
		createColorAttachments(const resources::Framebuffer& framebuffer)
		{
			std::vector<wgpu::RenderPassColorAttachment> result;
			for (size_t i = 0; i < framebuffer.colorAttachments.size(); i++)
			{
				if (i >= colorOps_.size())
				{
					throw std::runtime_error("Not enough color attachment operations specified for the framebuffer");
				}

				auto& ops = colorOps_[i];

				wgpu::RenderPassColorAttachment colorAttachment{};
				colorAttachment.view = framebuffer.colorAttachments[i];
				colorAttachment.loadOp = ops.loadOp;
				colorAttachment.storeOp = ops.storeOp;
				colorAttachment.clearValue = ops.clearColor;

				result.push_back(colorAttachment);
			}
			
			return result;
		}

		std::optional<wgpu::RenderPassDepthStencilAttachment>
		createDepthAttachment(const resources::Framebuffer& framebuffer)
		{
			if (!depthOps_ || !framebuffer.depthAttachment)
			{
				return std::nullopt;
			}

			wgpu::RenderPassDepthStencilAttachment depthAttachment{};
			depthAttachment.view = framebuffer.depthAttachment.value();
			depthAttachment.depthLoadOp = depthOps_->loadOp;
			depthAttachment.depthStoreOp = depthOps_->storeOp;
			depthAttachment.depthClearValue = depthOps_->clearDepth;

			return depthAttachment;
		}

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) override
		{
			auto framebuffer = registry.read<resources::Framebuffer>("framebuffer");

			auto colorAttachments = createColorAttachments(framebuffer);
			auto depthAttachment = createDepthAttachment(framebuffer);

			// Render pass descriptor
			wgpu::RenderPassDescriptor passDesc{};
			passDesc.colorAttachmentCount = static_cast<uint32_t>(colorAttachments.size());
			passDesc.colorAttachments = colorAttachments.data();
			passDesc.depthStencilAttachment = depthAttachment ? &*depthAttachment : nullptr;

			wgpu::RenderPassEncoder passEncoder = encoder.BeginRenderPass(&passDesc);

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

		void pipeline(const Pipeline& pipeline) override
		{
			pipeline_ = static_cast<const RenderPipeline&>(pipeline);
		}
		const Pipeline& pipeline() override { return pipeline_; }

	private:
		RenderPipeline pipeline_;
		Callback callback_;

		std::vector<ColorAttachmentOps> colorOps_;
		std::optional<DepthAttachmentOps> depthOps_ = std::nullopt;

	};
}
