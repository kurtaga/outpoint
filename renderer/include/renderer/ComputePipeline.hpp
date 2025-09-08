#pragma once

#include <vector>
#include <cstdint>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Pipeline.hpp"

namespace renderer
{
	class Device;

	struct ComputePipelineDesc : public PipelineDesc
	{
		// Shader
		ShaderDesc computeShader;
	};

	class ComputePipeline : public Pipeline
	{
	public:
		ComputePipeline() = default;

		ComputePipeline(const ComputePipelineDesc& descriptor);

		ComputePipeline(const ComputePipelineDesc& descriptor, Device& device);

		void build(Device& device);

		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const override;

		// Getters
		wgpu::ComputePipeline& handle() { return handle_; }

	private:
		ComputePipelineDesc descriptor_;
		wgpu::ComputePipeline handle_;
	};
}