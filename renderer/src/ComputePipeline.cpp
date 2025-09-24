#include "renderer/ComputePipeline.hpp"

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/Shader.hpp"

namespace renderer
{
	ComputePipeline::ComputePipeline(const ComputePipelineDesc& desc, Device& device)
		: desc_(desc)
	{
		build(device);
	}

	void ComputePipeline::build(Device& device)
	{
		// Compile compute shader
		Shader computeShader{ device, Shader::Stage::Compute,
			desc_.shaderDesc.path, desc_.shaderDesc.entry };

		// Build bind group layouts
		bindGroupLayouts_.clear();
		for (auto& bindGroupDesc: desc_.layoutDesc.bindGroupDescs)
		{
			std::vector<wgpu::BindGroupLayoutEntry> entries;
			entries.reserve(bindGroupDesc.entryDescs.size());
			// Fill entries
			for (auto& entryDesc : bindGroupDesc.entryDescs)
			{
				wgpu::BindGroupLayoutEntry entry{};
				entry.binding = entryDesc.slot;
				entry.visibility = entryDesc.visibility;
				entry.buffer.type = entryDesc.type;
				entry.buffer.hasDynamicOffset = entryDesc.isDynamic;
				entry.buffer.minBindingSize = 0; // TODO: refine if needed

				entries.push_back(entry);
			}

			wgpu::BindGroupLayoutDescriptor bglDesc{};
			bglDesc.entryCount = static_cast<uint32_t>(entries.size());
			bglDesc.entries = entries.data();

			bindGroupLayouts_.push_back(device.handle().CreateBindGroupLayout(&bglDesc));
		}

		// Build pipeline layout
		wgpu::PipelineLayoutDescriptor wgpuLayoutDesc{};
		wgpuLayoutDesc.bindGroupLayoutCount = static_cast<uint32_t>(bindGroupLayouts_.size());
		wgpuLayoutDesc.bindGroupLayouts = bindGroupLayouts_.data();

		layout_ = device.handle().CreatePipelineLayout(&wgpuLayoutDesc);

		// Build compute pipeline
		wgpu::ComputePipelineDescriptor wgpuPipelineDesc{};
		wgpuPipelineDesc.layout = layout_;
		wgpuPipelineDesc.compute.module = computeShader.module();
		wgpuPipelineDesc.compute.entryPoint = computeShader.entry().c_str();

		pipeline_ = device.handle().CreateComputePipeline(&wgpuPipelineDesc);
	}

	wgpu::BindGroupLayout ComputePipeline::bindGroupLayout(uint32_t index) const
	{
		if (index >= bindGroupLayouts_.size())
		{
			throw std::runtime_error("BindGroupLayout index out of range");
		}
		return bindGroupLayouts_[index];
	}
}