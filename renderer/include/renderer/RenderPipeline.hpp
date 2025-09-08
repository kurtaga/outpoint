#pragma once

#include <vector>
#include <optional>
#include <cstdint>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Pipeline.hpp"

namespace renderer
{
	class Device;

	struct ColorTargetDesc
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm;
		wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
	};

	struct DepthTargetDesc
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::Depth24Plus;
		wgpu::CompareFunction compare = wgpu::CompareFunction::Less;
	};

	struct VertexLayoutDesc
	{
		std::vector<wgpu::VertexAttribute> attributes;
		uint64_t stride = 0;
		wgpu::VertexStepMode stepMode = wgpu::VertexStepMode::Vertex;
	};

	struct RenderPipelineDesc : public PipelineDesc
	{
		// Shaders
		ShaderDesc vertexShader;
		ShaderDesc fragmentShader;

		// Vertex layout
		std::vector<VertexLayoutDesc> vertexLayouts;

		// Target states
		std::vector<ColorTargetDesc> colorTargets;
		std::optional<DepthTargetDesc> depthTarget;
	};

	class RenderPipeline : public Pipeline
	{
	public:
		RenderPipeline() = default;

		RenderPipeline(const RenderPipelineDesc& descriptor);

		RenderPipeline(const RenderPipelineDesc& descriptor, Device& device);

		void build(Device& device) override;

		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const override;

		// Getters
		wgpu::RenderPipeline& handle() { return handle_; }


	private:
		RenderPipelineDesc descriptor_;
		wgpu::RenderPipeline handle_;
	};
}