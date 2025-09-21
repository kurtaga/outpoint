#pragma once

#include <string>
#include <functional>

#include "renderer/Pass.hpp"
#include "renderer/ComputePipeline.hpp"
#include "core/FrameInput.hpp"
#include "core/FrameBuffer.hpp"

namespace renderer
{
	struct Dim3
	{
		uint32_t x = 1;
		uint32_t y = 1;
		uint32_t z = 1;
	};

	class ComputePass : public Pass
	{
	public:
		friend class ComputePassBuilder;
		friend class RenderGraph;

		using Callback = std::function<void(ComputePass& pass, wgpu::ComputePassEncoder& passEncoder,
			rrc::Registry& registry, core::FrameInput& frameInput, core::FrameBuffer& frameBuffer)>;

		ComputePass(std::string name);

		void prepare(wgpu::ComputePassEncoder passEncoder, Device& device);

		void dispatch(wgpu::ComputePassEncoder& passEncoder, uint32_t countX,
			uint32_t countY = 1, uint32_t countZ = 1) const;

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry,
			core::FrameInput& frameInput, core::FrameBuffer& frameBuffer) override;

		ComputePipelineDesc& pipelineDescriptor() override { return pipelineDescriptor_; }

	private:
		ComputePipelineDesc pipelineDescriptor_;

		Callback callback_;

		Dim3 workgroupSize_;
	};
}