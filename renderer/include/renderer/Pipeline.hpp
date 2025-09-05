#pragma once

#include <filesystem>

#include <webgpu/webgpu_cpp.h>

#include <renderer/Device.hpp>
#include <renderer/Shader.hpp>

namespace renderer
{
	struct ColorTargetState
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm;
		wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
	};

	struct DepthTargetState
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::Depth24Plus;
		wgpu::CompareFunction compare = wgpu::CompareFunction::Less;
	};

	struct VertexBufferLayout
	{
		std::vector<wgpu::VertexAttribute> attributes;
		uint64_t stride = 0;
		wgpu::VertexStepMode stepMode = wgpu::VertexStepMode::Vertex;
	};

	struct ShaderInfo
	{
		std::filesystem::path path;
		std::string entry;
	};

	struct RenderPipelineDescriptor
	{
		// Shaders
		ShaderInfo vertexShader;
		ShaderInfo fragmentShader;

		// Vertex layout
		std::vector<VertexBufferLayout> vertexLayouts;

		// Target states
		std::vector<ColorTargetState> colorTargetStates;
		std::optional<DepthTargetState> depthTargetState;
	};

	struct BindingLayout
	{
		uint32_t binding;
		wgpu::ShaderStage visibility;
		wgpu::BufferBindingType type;
	};

	struct ComputePipelineDescriptor
	{
		// Shader
		ShaderInfo computeShader;

		std::vector<BindingLayout> bindings;
	};

	class Pipeline
	{
	public:
		virtual ~Pipeline() = default;

		virtual void build(Device& device) = 0;

		virtual wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const = 0;

	};

	// Todo: pipeline cache
	class RenderPipeline : public Pipeline
	{
	public:
		RenderPipeline() = default;

		RenderPipeline(const RenderPipelineDescriptor& descriptor)
			: descriptor_(descriptor)
		{
		}

		RenderPipeline(const RenderPipelineDescriptor& descriptor, Device& device)
			: descriptor_(descriptor)
		{
			build(device);
		}

		void build(Device& device) override
		{
			// Compile shaders
			Shader vertexShader{ device, Shader::Stage::Vertex,
				descriptor_.vertexShader.path, descriptor_.vertexShader.entry };
			Shader fragmentShader{ device, Shader::Stage::Fragment,
				descriptor_.fragmentShader.path, descriptor_.fragmentShader.entry };

			// Vertex buffer layouts
			std::vector<wgpu::VertexBufferLayout> vertexBufferLayouts;
			vertexBufferLayouts.reserve(descriptor_.vertexLayouts.size());

			for (auto& layout : descriptor_.vertexLayouts)
			{
				wgpu::VertexBufferLayout vbl{};
				vbl.arrayStride = layout.stride;
				vbl.stepMode = layout.stepMode;
				vbl.attributeCount = static_cast<uint32_t>(layout.attributes.size());
				vbl.attributes = layout.attributes.data();
				vertexBufferLayouts.push_back(vbl);
			}

			// Color targets
			std::vector<wgpu::ColorTargetState> colorStates;
			for (auto& colorTargetState : descriptor_.colorTargetStates)
			{
				wgpu::ColorTargetState colorState{};
				colorState.format = colorTargetState.format;
				colorState.writeMask = colorTargetState.writeMask;
				colorStates.push_back(colorState);
			}

			// Depth target
			wgpu::DepthStencilState depthState{};
			if (descriptor_.depthTargetState)
			{
				depthState.format = descriptor_.depthTargetState->format;
				depthState.depthCompare = descriptor_.depthTargetState->compare;
				depthState.depthWriteEnabled = true;
			}

			// Fragment
			wgpu::FragmentState fragmentState{};
			fragmentState.module = fragmentShader.module();
			fragmentState.entryPoint = fragmentShader.entry().c_str();
			fragmentState.targetCount = static_cast<uint32_t>(colorStates.size());
			fragmentState.targets = colorStates.data();

			// Pipeline descriptor
			wgpu::RenderPipelineDescriptor pipelineDesc{};
			pipelineDesc.vertex.module = vertexShader.module();
			pipelineDesc.vertex.entryPoint = vertexShader.entry().c_str();
			pipelineDesc.vertex.bufferCount = static_cast<uint32_t>(vertexBufferLayouts.size());
			pipelineDesc.vertex.buffers = vertexBufferLayouts.data();
			pipelineDesc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
			pipelineDesc.primitive.frontFace = wgpu::FrontFace::CCW;
			pipelineDesc.primitive.cullMode = wgpu::CullMode::None;
			pipelineDesc.fragment = &fragmentState;

			handle_ = device.handle().CreateRenderPipeline(&pipelineDesc);
		}

		wgpu::RenderPipeline& handle() { return handle_; }

		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const override
		{
			return handle_.GetBindGroupLayout(index);
		}

	private:
		RenderPipelineDescriptor descriptor_;
		wgpu::RenderPipeline handle_;
	};

	class ComputePipeline : public Pipeline
	{
	public:
		ComputePipeline() = default;

		ComputePipeline(const ComputePipelineDescriptor& descriptor)
			: descriptor_(descriptor)
		{
		}

		ComputePipeline(const ComputePipelineDescriptor& descriptor, Device& device)
			: descriptor_(descriptor)
		{
			build(device);
		}

		void build(Device& device)
		{
			// Compile compute shader
			Shader computeShader{ device, Shader::Stage::Compute,
								  descriptor_.computeShader.path,
								  descriptor_.computeShader.entry };

			// Pipeline descriptor
			wgpu::ComputePipelineDescriptor pipelineDesc{};
			pipelineDesc.compute.module = computeShader.module();
			pipelineDesc.compute.entryPoint = computeShader.entry().c_str();

			handle_ = device.handle().CreateComputePipeline(&pipelineDesc);
		}
		wgpu::ComputePipeline& handle() { return handle_; }

		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const override
		{
			return handle_.GetBindGroupLayout(index);
		}

	private:
		ComputePipelineDescriptor descriptor_;
		wgpu::ComputePipeline handle_;
	};
}