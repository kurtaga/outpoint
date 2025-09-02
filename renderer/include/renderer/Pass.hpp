#pragma once

#include <string>
#include <vector>
#include <functional>
#include <variant>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "rrc/Resource.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "renderer/Pipeline.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
	struct DispatchSize
	{
		uint32_t x = 1;
		uint32_t y = 1;
		uint32_t z = 1;
	};

	struct AttachmentOps
	{
		wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
		wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
		wgpu::Color clearColor = { 0, 0, 0, 1 };
		float clearDepth = 1.0f; // TODO: separete in two structs?
	};

	struct ExecuteContext
	{
		ExecuteContext(wgpu::CommandEncoder& enc, GpuDevice& dev,
			rrc::Registry& reg, std::vector<rrc::Resource*> res)
			: encoder(enc), device(dev), registry(reg), resources(std::move(res))
		{
		}

		virtual ~ExecuteContext() = default;
		wgpu::CommandEncoder& encoder;
		GpuDevice& device;
		rrc::Registry& registry;
		std::vector<rrc::Resource*> resources;
	};

	struct RenderExecuteContext : ExecuteContext
	{
		RenderExecuteContext(wgpu::CommandEncoder& enc, GpuDevice& dev,
			rrc::Registry& reg, std::vector<rrc::Resource*> res, RenderTarget& target,
			std::vector<AttachmentOps> colorOps, std::optional<AttachmentOps> depthOps)
			: ExecuteContext(enc, dev, reg, std::move(res)), renderTarget(target),
			colorOps(std::move(colorOps)), depthOps(std::move(depthOps))
		{
		}
		RenderTarget& renderTarget;
		std::vector<AttachmentOps> colorOps;
		std::optional<AttachmentOps> depthOps;
	};

	struct ComputeExecuteContext : ExecuteContext
	{

		ComputeExecuteContext(wgpu::CommandEncoder& enc, GpuDevice& dev,
			rrc::Registry& reg, std::vector<rrc::Resource*> res, DispatchSize dis)
			: ExecuteContext(enc, dev, reg, std::move(res)), dispatchSize(dis)
		{
		}

		DispatchSize dispatchSize;
	};

	class Pass
	{
	public:
		Pass(std::string name)
			: name_(std::move(name))
		{
		}

		virtual ~Pass() = default;

		virtual void execute(const ExecuteContext& context) = 0;

		// Getters
		virtual const char* name() const { return name_.c_str(); }
		virtual const Pipeline& pipeline() = 0;


	protected:
		friend class ComputePassBuilder;
		std::string name_;
	};

	class ComputePass : public Pass
	{
	public:
		ComputePass(std::string name, const ComputePipeline& pipeline)
			: Pass(std::move(name)), pipeline_(pipeline)
		{
		}

		ComputePass(std::string name)
			: Pass(std::move(name))
		{
		}

		void execute(const ExecuteContext& ctx) override
		{
			auto& context = static_cast<const ComputeExecuteContext&>(ctx);

			// Begin compute pass
			wgpu::ComputePassDescriptor computeDesc{};
			wgpu::ComputePassEncoder pass = context.encoder.BeginComputePass(&computeDesc);

			pass.SetPipeline(pipeline_.handle());

			auto& pcGpu = context.registry.read<resources::PointCloudGpu>(*context.resources[0]);
			wgpu::BindGroupEntry entry{};
			entry.binding = 0;
			entry.buffer = pcGpu.buffer.handle();
			entry.offset = 0;
			entry.size = pcGpu.buffer.size();

			wgpu::BindGroupDescriptor bgDesc{};
			bgDesc.layout = pipeline_.handle().GetBindGroupLayout(0);
			bgDesc.entryCount = 1;
			bgDesc.entries = &entry;

			wgpu::BindGroup bindGroup = context.device.handle().CreateBindGroup(&bgDesc);

			pass.SetBindGroup(0, bindGroup);

			// Dispatch based on descriptor
			pass.DispatchWorkgroups(
				context.dispatchSize.x,
				context.dispatchSize.y,
				context.dispatchSize.z
			);

			pass.End();
		}

		const ComputePipeline& pipeline() override { return pipeline_; }

	private:
		friend class ComputePassBuilder;

		ComputePipeline pipeline_;
	};

	class RenderPass : public Pass
	{
	public:
		RenderPass(std::string name, const RenderPipeline& pipeline)
			: Pass(std::move(name)), pipeline_(pipeline)
		{
		}

		RenderPass(std::string name)
			: Pass(std::move(name))
		{
		}

		void execute(const ExecuteContext& ctx) override
		{
			auto& context = static_cast<const RenderExecuteContext&>(ctx);

			RenderTarget::TargetViews views = context.renderTarget.acquire();

			// Build color attachments
			std::vector<wgpu::RenderPassColorAttachment> colorAttachments;
			for (size_t i = 0; i < views.colors.size(); i++)
			{
				auto& ops = context.colorOps[i];

				wgpu::RenderPassColorAttachment colorAttachment{};
				colorAttachment.view = views.colors[i];
				colorAttachment.loadOp = ops.loadOp;
				colorAttachment.storeOp = ops.storeOp;
				colorAttachment.clearValue = ops.clearColor;
				colorAttachments.push_back(colorAttachment);
			}

			// Depth attachment
			wgpu::RenderPassDepthStencilAttachment depthAttachment{};
			if (context.depthOps && views.depth)
			{
				auto& ops = context.depthOps;

				depthAttachment.view = views.depth;
				depthAttachment.depthLoadOp = ops->loadOp;
				depthAttachment.depthStoreOp = ops->storeOp;
				depthAttachment.depthClearValue = ops->clearDepth;
			}

			// Render pass descriptor
			wgpu::RenderPassDescriptor passDesc{};
			passDesc.colorAttachmentCount = static_cast<uint32_t>(colorAttachments.size());
			passDesc.colorAttachments = colorAttachments.data();
			passDesc.depthStencilAttachment = (context.depthOps && views.depth) ? &depthAttachment : nullptr;

			wgpu::RenderPassEncoder pass = context.encoder.BeginRenderPass(&passDesc);
			pass.SetPipeline(pipeline_.handle());

			// Example: consume GPU resource
			auto& pcGpu = context.registry.read<resources::PointCloudGpu>(*context.resources[0]);
			pass.SetVertexBuffer(0, pcGpu.buffer.handle());
			pass.Draw(6, pcGpu.count, 0, 0);

			pass.End();
		}

		const Pipeline& pipeline() override { return pipeline_; }

	private:
		friend class RenderPassBuilder;

		RenderPipeline pipeline_;
	};
}
