//#include "renderer/RenderPipeline.hpp"
//
//#include <webgpu/webgpu_cpp.h>
//
//#include "renderer/Shader.hpp"
//
//namespace renderer
//{
//	RenderPipeline::RenderPipeline(const RenderPipelineDesc& descriptor)
//		: descriptor_(descriptor)
//	{
//	}
//
//	RenderPipeline::RenderPipeline(const RenderPipelineDesc& descriptor, Device& device)
//		: descriptor_(descriptor)
//	{
//		build(device);
//	}
//
//	void RenderPipeline::build(Device& device)
//	{
//		// Compile shaders
//		Shader vertexShader{ device, Shader::Stage::Vertex,
//			descriptor_.vertexShader.path, descriptor_.vertexShader.entry };
//		Shader fragmentShader{ device, Shader::Stage::Fragment,
//			descriptor_.fragmentShader.path, descriptor_.fragmentShader.entry };
//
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
//				entry.buffer.hasDynamicOffset = false;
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
//		// Vertex buffer layouts
//		std::vector<wgpu::VertexBufferLayout> vertexBufferLayouts;
//		vertexBufferLayouts.reserve(descriptor_.vertexLayouts.size());
//
//		for (auto& layout : descriptor_.vertexLayouts)
//		{
//			wgpu::VertexBufferLayout vbl{};
//			vbl.arrayStride = layout.stride;
//			vbl.stepMode = layout.stepMode;
//			vbl.attributeCount = static_cast<uint32_t>(layout.attributes.size());
//			vbl.attributes = layout.attributes.data();
//			vertexBufferLayouts.push_back(vbl);
//		}
//
//		// Color targets
//		std::vector<wgpu::ColorTargetState> colorStates;
//		std::vector<wgpu::BlendState > blendStates;
//		for (auto& colorTargetState : descriptor_.colorTargets)
//		{
//			wgpu::ColorTargetState colorState{};
//			colorState.format = colorTargetState.format;
//			colorState.writeMask = colorTargetState.writeMask;
//
//
//			switch (colorTargetState.blendMode)
//			{
//			case BlendMode::None:
//				colorState.blend = nullptr;
//				break;
//			case BlendMode::Blend:
//			{
//				blendStates.emplace_back();
//				auto& blendState = blendStates.back();
//				blendState.color.srcFactor = wgpu::BlendFactor::SrcAlpha;
//				blendState.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
//				blendState.color.operation = wgpu::BlendOperation::Add;
//
//				colorState.blend = &blendState;
//				break;
//			}
//			case BlendMode::Premultiplied:
//			{
//				blendStates.emplace_back();
//				auto& blendState = blendStates.back();
//				blendState.color.srcFactor = wgpu::BlendFactor::One;
//				blendState.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
//				blendState.color.operation = wgpu::BlendOperation::Add;
//
//				colorState.blend = &blendState;
//				break;
//			}
//			default:
//				colorState.blend = nullptr;
//				break;
//			}
//
//			colorStates.push_back(colorState);
//		}
//
//		// Depth target
//		wgpu::DepthStencilState depthState{};
//		if (descriptor_.depthTarget)
//		{
//			depthState.format = descriptor_.depthTarget->format;
//			depthState.depthCompare = descriptor_.depthTarget->compare;
//			depthState.depthWriteEnabled = descriptor_.depthTarget->write;
//		}
//
//		// Fragment
//		wgpu::FragmentState fragmentState{};
//		fragmentState.module = fragmentShader.module();
//		fragmentState.entryPoint = fragmentShader.entry().c_str();
//		fragmentState.targetCount = static_cast<uint32_t>(colorStates.size());
//		fragmentState.targets = colorStates.data();
//
//		// Pipeline descriptor
//		wgpu::RenderPipelineDescriptor pipelineDesc{};
//		pipelineDesc.layout = descriptor_.bindGroupLayouts.empty() ? nullptr : pipelineLayout;
//		pipelineDesc.vertex.module = vertexShader.module();
//		pipelineDesc.vertex.entryPoint = vertexShader.entry().c_str();
//		pipelineDesc.vertex.bufferCount = static_cast<uint32_t>(vertexBufferLayouts.size());
//		pipelineDesc.vertex.buffers = vertexBufferLayouts.data();
//		pipelineDesc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
//		pipelineDesc.primitive.frontFace = wgpu::FrontFace::CCW;
//		pipelineDesc.primitive.cullMode = wgpu::CullMode::None;
//		pipelineDesc.fragment = &fragmentState;
//		pipelineDesc.depthStencil = &depthState;
//
//		handle_ = device.handle().CreateRenderPipeline(&pipelineDesc);
//	}
//
//
//	wgpu::BindGroupLayout RenderPipeline::bindGroupLayout(uint32_t index) const
//	{
//		return handle_.GetBindGroupLayout(index);
//	}
//}