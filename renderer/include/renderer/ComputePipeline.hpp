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

		bool operator==(const ComputePipelineDesc& o) const noexcept
		{
			return computeShader == o.computeShader;
		}
	};
}

namespace std
{
	template<> struct hash<renderer::ComputePipelineDesc>
	{
		size_t operator()(const renderer::ComputePipelineDesc d) const noexcept
		{
			size_t h = std::hash<renderer::ShaderDesc>()(d.computeShader);

			for (auto const& bgl : d.bindGroupLayouts)
			{
				h ^= std::hash<renderer::BindGroupLayoutDesc>()(bgl)
					+ 0x9e3779b9 + (h << 6) + (h >> 2);
			}

			return h;
		}
	};
}

namespace renderer
{
	class ComputePipeline : public Pipeline
	{
	public:
		ComputePipeline() = default;

		ComputePipeline(const ComputePipelineDesc& descriptor);

		ComputePipeline(const ComputePipelineDesc& descriptor, Device& device);

		void build(Device& device);

		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const override;

		// Getters
		ComputePipelineDesc& descriptor() { return descriptor_; }
		wgpu::ComputePipeline& handle() { return handle_; }

	private:
		ComputePipelineDesc descriptor_;
		wgpu::ComputePipeline handle_;
	};
}