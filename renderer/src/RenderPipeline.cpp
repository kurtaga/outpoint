#include "renderer/RenderPipeline.hpp"

#include <webgpu/webgpu_cpp.h>

#include "renderer/Shader.hpp"

namespace renderer
{
	RenderPipeline::RenderPipeline(const RenderPipelineDesc& desc, Device& device)
		: desc_(desc)
	{
		build(device);
	}

	void RenderPipeline::build(Device& device)
	{
		// Compile shaders
		Shader vertexShader{ device, Shader::Stage::Vertex,
			desc_.vertexShaderDesc.path, desc_.vertexShaderDesc.entry };
		Shader fragmentShader{ device, Shader::Stage::Fragment,
			desc_.fragmentShaderDesc.path, desc_.fragmentShaderDesc.entry };

		// Build bind group layouts
		bindGroupLayouts_.clear();
		
		for (auto& bindGroupDesc : desc_.layoutDesc.bindGroupDescs)
		{
			std::vector<wgpu::BindGroupLayoutEntry> entries;
			entries.reserve(bindGroupDesc.entryDescs.size()); // must reserve to avoid reallocation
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

		// Vertex buffer layouts
		std::vector<wgpu::VertexBufferLayout> wgpuVertexBufferLayouts;
		wgpuVertexBufferLayouts.reserve(desc_.vertexBufferDescs.size());
		for (auto& vertexBufferDesc : desc_.vertexBufferDescs)
		{
			wgpu::VertexBufferLayout wgpuVertexBufferLayout{};
			wgpuVertexBufferLayout.arrayStride = vertexBufferDesc.stride;
			wgpuVertexBufferLayout.stepMode = vertexBufferDesc.stepMode;
			wgpuVertexBufferLayout.attributeCount = static_cast<uint32_t>(vertexBufferDesc.attributes.size());
			wgpuVertexBufferLayout.attributes = vertexBufferDesc.attributes.data();

			wgpuVertexBufferLayouts.push_back(wgpuVertexBufferLayout);
		}

		// Color targets
		std::vector<wgpu::ColorTargetState> wgpuColorTargetStates;
		std::vector<wgpu::BlendState > wgpuBlendStates;
		wgpuBlendStates.reserve(desc_.colorTargetDescs.size());
		for (auto& colorTargetDesc : desc_.colorTargetDescs)
		{
			wgpu::ColorTargetState wgpuColorTargetState{};
			wgpuColorTargetState.format = colorTargetDesc.format;
			wgpuColorTargetState.writeMask = colorTargetDesc.writeMask;

			switch (colorTargetDesc.blendMode)
			{
			case BlendMode::None:
				wgpuColorTargetState.blend = nullptr;
				break;
			case BlendMode::Blend:
			{
				wgpuBlendStates.emplace_back();
				auto& wgpuBlendState = wgpuBlendStates.back();
				wgpuBlendState.color.srcFactor = wgpu::BlendFactor::SrcAlpha;
				wgpuBlendState.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
				wgpuBlendState.color.operation = wgpu::BlendOperation::Add;

				wgpuColorTargetState.blend = &wgpuBlendState;
				break;
			}
			case BlendMode::Premultiplied:
			{
				wgpuBlendStates.emplace_back();
				auto& wgpuBlendState = wgpuBlendStates.back();
				wgpuBlendState.color.srcFactor = wgpu::BlendFactor::One;
				wgpuBlendState.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
				wgpuBlendState.color.operation = wgpu::BlendOperation::Add;

				wgpuColorTargetState.blend = &wgpuBlendState;
				break;
			}
			default:
				wgpuColorTargetState.blend = nullptr;
				break;
			}

			wgpuColorTargetStates.push_back(wgpuColorTargetState);
		}

		// Depth target
		wgpu::DepthStencilState wgpuDepthTargetState{};
		if (desc_.depthTargetDesc)
		{
			wgpuDepthTargetState.format = desc_.depthTargetDesc->format;
			wgpuDepthTargetState.depthCompare = desc_.depthTargetDesc->compare;
			wgpuDepthTargetState.depthWriteEnabled = desc_.depthTargetDesc->write;
		}

		// Fragment
		wgpu::FragmentState wgpuFragmentState{};
		wgpuFragmentState.module = fragmentShader.module();
		wgpuFragmentState.entryPoint = fragmentShader.entry().c_str();
		wgpuFragmentState.targetCount = static_cast<uint32_t>(wgpuColorTargetStates.size());
		wgpuFragmentState.targets = wgpuColorTargetStates.data();

		// Pipeline descriptor
		wgpu::RenderPipelineDescriptor wgpuPipelineDesc{};
		wgpuPipelineDesc.layout = layout_;
		wgpuPipelineDesc.vertex.module = vertexShader.module();
		wgpuPipelineDesc.vertex.entryPoint = vertexShader.entry().c_str();
		wgpuPipelineDesc.vertex.bufferCount = static_cast<uint32_t>(wgpuVertexBufferLayouts.size());
		wgpuPipelineDesc.vertex.buffers = wgpuVertexBufferLayouts.data();
		wgpuPipelineDesc.primitive.topology = desc_.rasterStateDesc.topology;
		wgpuPipelineDesc.primitive.frontFace = desc_.rasterStateDesc.frontFace;
		wgpuPipelineDesc.primitive.cullMode = desc_.rasterStateDesc.cullMode;
		wgpuPipelineDesc.fragment = &wgpuFragmentState;
		wgpuPipelineDesc.depthStencil = &wgpuDepthTargetState;

		pipeline_ = device.handle().CreateRenderPipeline(&wgpuPipelineDesc);
	}

	wgpu::BindGroupLayout RenderPipeline::bindGroupLayout(uint32_t index) const
	{
		if (index >= bindGroupLayouts_.size())
		{
			throw std::runtime_error("BindGroupLayout index out of range");
		}
		return bindGroupLayouts_[index];
	}
}