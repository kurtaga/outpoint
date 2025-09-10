#pragma once

#include <string>
#include <functional>

#include "renderer/Pass.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{
	class ComputePass : public Pass
	{
	public:
		friend class ComputePassBuilder;
		friend class RenderGraph;

		using Callback = std::function<void(wgpu::ComputePassEncoder&, rrc::Registry&, ComputePass& pass)>;

		ComputePass(std::string name, const ComputePipeline& pipeline);

		ComputePass(std::string name);

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) override;

		void build(Device& device) override;

		// Getters
		PipelineDesc& pipelineDescriptor() override { return pipelineDescriptor_; }
		const ComputePipeline& pipeline() override { return pipeline_; }

	private:
		ComputePipelineDesc pipelineDescriptor_;
		ComputePipeline pipeline_;

		Callback callback_;
	};
}