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
			desc_.shader.path, desc_.shader.entry };

		// Build bind group layouts
		bindGroupLayouts_.clear();
		for (auto& bindGroupLayout: desc_.layout.bindGroups)
		{
			std::vector<wgpu::BindGroupLayoutEntry> entries;
			entries.reserve(bindGroupLayout.entries.size());
			// Fill entries
			for (auto& layoutEntry : bindGroupLayout.entries)
			{
				wgpu::BindGroupLayoutEntry entry{};
				entry.nextInChain = nullptr;
				entry.binding = layoutEntry.index;
				entry.visibility = layoutEntry.visibility;

				std::visit(
					[&](auto const& desc)
					{
						using T = std::decay_t<decltype(desc)>;

						if constexpr (std::is_same_v<T, BufferEntryDesc>)
						{
							entry.buffer.type = desc.type;
							entry.buffer.hasDynamicOffset = desc.isDynamic;
							entry.buffer.minBindingSize = 0; // TODO: refine if you want
						}
						else if constexpr (std::is_same_v<T, TextureEntryDesc>)
						{
							entry.texture.sampleType = desc.sampleType;
							entry.texture.viewDimension = desc.viewDimension;
							entry.texture.multisampled = desc.multisampled;
						}
						else if constexpr (std::is_same_v<T, SamplerEntryDesc>)
						{
							entry.sampler.type = desc.type;
						}
					},
					layoutEntry.desc
				);
				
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