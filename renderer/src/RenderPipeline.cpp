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
			desc_.vertexShader.path, desc_.vertexShader.entry };
		Shader fragmentShader{ device, Shader::Stage::Fragment,
			desc_.fragmentShader.path, desc_.fragmentShader.entry };

		// Build bind group layouts
		bindGroupLayouts_.clear();
		
		for (auto& bindGroupLayout : desc_.layout.bindGroups)
		{
			std::vector<wgpu::BindGroupLayoutEntry> entries;
			entries.reserve(bindGroupLayout.entries.size()); // must reserve to avoid reallocation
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

		// Vertex buffer layouts
		std::vector<wgpu::VertexBufferLayout> wgpuVertexBufferLayouts;
		wgpuVertexBufferLayouts.reserve(desc_.vertexBufferLayouts.size());
		for (auto& vertexBufferLayout : desc_.vertexBufferLayouts)
		{
			wgpu::VertexBufferLayout wgpuVertexBufferLayout{};
			wgpuVertexBufferLayout.arrayStride = vertexBufferLayout.stride;
			wgpuVertexBufferLayout.stepMode = vertexBufferLayout.stepMode;
			wgpuVertexBufferLayout.attributeCount = static_cast<uint32_t>(vertexBufferLayout.attributes.size());
			wgpuVertexBufferLayout.attributes = vertexBufferLayout.attributes.data();

			wgpuVertexBufferLayouts.push_back(wgpuVertexBufferLayout);
		}

		// Color targets
		std::vector<wgpu::ColorTargetState> wgpuColorTargetStates;
		std::vector<wgpu::BlendState > wgpuBlendStates;
		wgpuBlendStates.reserve(desc_.colorTargets.size());
		for (auto& colorTargetDesc : desc_.colorTargets)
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
		bool hasDepth = desc_.depthTarget.has_value();

		wgpu::DepthStencilState wgpuDepthTargetState{};
		if (hasDepth)
		{
			wgpuDepthTargetState.format = desc_.depthTarget->format;
			wgpuDepthTargetState.depthCompare = desc_.depthTarget->compare;
			wgpuDepthTargetState.depthWriteEnabled = desc_.depthTarget->write;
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
		wgpuPipelineDesc.primitive.topology = desc_.rasterState.topology;
		wgpuPipelineDesc.primitive.frontFace = desc_.rasterState.frontFace;
		wgpuPipelineDesc.primitive.cullMode = desc_.rasterState.cullMode;
		wgpuPipelineDesc.fragment = &wgpuFragmentState;
		if (hasDepth)
		{
			wgpuPipelineDesc.depthStencil = &wgpuDepthTargetState;
		}
		else {
			wgpuPipelineDesc.depthStencil = nullptr;
		}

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