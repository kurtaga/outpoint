//#include "renderer/ComputePipeline.hpp"
//
//#include <webgpu/webgpu_cpp.h>
//
//#include "renderer/Device.hpp"
//#include "renderer/Shader.hpp"
//
//namespace renderer
//{
//	ComputePipeline::ComputePipeline(const ComputePipelineDesc& descriptor)
//		: descriptor_(descriptor)
//	{
//	}
//
//	ComputePipeline::ComputePipeline(const ComputePipelineDesc& descriptor, Device& device)
//		: descriptor_(descriptor)
//	{
//		build(device);
//	}
//
//	void ComputePipeline::build(Device& device)
//	{
//		// Compile compute shader
//		Shader computeShader{ device, Shader::Stage::Compute,
//			descriptor_.computeShader.path, descriptor_.computeShader.entry };
//
//		// TODO: below is some duplicate code as in RenderPipeline::build()
//		// Bind group layouts
//		std::vector<wgpu::BindGroupLayout> bindGroupLayouts;
//		bindGroupLayouts.reserve(descriptor_.bindGroupLayouts.size());
//
//		for (auto& groupDesc : descriptor_.bindGroupLayouts)
//		{
//			std::vector<wgpu::BindGroupLayoutEntry> entries;
//			entries.reserve(groupDesc.bindings.size());
//
//			for (auto& groupBinding : groupDesc.bindings)
//			{
//				wgpu::BindGroupLayoutEntry entry{};
//				entry.binding = groupBinding.index;
//				entry.visibility = groupBinding.visibility;
//				entry.buffer.type = groupBinding.type;
//				entry.buffer.hasDynamicOffset = groupBinding.dynamic;
//				entry.buffer.minBindingSize = 0; // can refine if needed
//				entries.push_back(entry);
//			}
//
//			wgpu::BindGroupLayoutDescriptor bglDesc{};
//			bglDesc.entryCount = static_cast<uint32_t>(entries.size());
//			bglDesc.entries = entries.data();
//
//			bindGroupLayouts.push_back(device.handle().CreateBindGroupLayout(&bglDesc));
//		}
//
//		// Pipeline layout
//		wgpu::PipelineLayoutDescriptor layoutDesc{};
//		layoutDesc.bindGroupLayoutCount = static_cast<uint32_t>(bindGroupLayouts.size());
//		layoutDesc.bindGroupLayouts = bindGroupLayouts.data();
//
//		wgpu::PipelineLayout pipelineLayout = device.handle().CreatePipelineLayout(&layoutDesc);
//
//		// Pipeline descriptor
//		wgpu::ComputePipelineDescriptor pipelineDesc{};
//		pipelineDesc.layout = descriptor_.bindGroupLayouts.empty() ? nullptr : pipelineLayout;
//		pipelineDesc.compute.module = computeShader.module();
//		pipelineDesc.compute.entryPoint = computeShader.entry().c_str();
//
//		handle_ = device.handle().CreateComputePipeline(&pipelineDesc);
//	}
//
//	wgpu::BindGroupLayout ComputePipeline::bindGroupLayout(uint32_t index) const
//	{
//		return handle_.GetBindGroupLayout(index);
//	}
//}