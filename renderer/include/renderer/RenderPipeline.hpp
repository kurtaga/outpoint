#pragma once

#include <vector>
#include <optional>
#include <cstdint>

#include <webgpu/webgpu_cpp.h>

#include "renderer/ComputePipeline.hpp"

namespace renderer
{
	class Device;

	enum class BlendMode
	{
		None, // Doesn't multiple RGB with alpha (opaque)
		Blend, // Multiplies RGB with alpha
		Premultiplied, // RGB is multiplied with alpha in the shader
	};

	struct ColorTarget
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm;
		wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
		BlendMode blendMode = BlendMode::None;
	};

	struct DepthTarget
	{
		wgpu::TextureFormat format = wgpu::TextureFormat::Depth24Plus;
		wgpu::CompareFunction compare = wgpu::CompareFunction::Less;
		bool write = true;
	};

	struct VertexBufferLayout
	{
		std::vector<wgpu::VertexAttribute> attributes;
		uint64_t stride = 0;
		wgpu::VertexStepMode stepMode = wgpu::VertexStepMode::Vertex;
	};

	struct RasterState
	{
		wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
		wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
		wgpu::CullMode cullMode = wgpu::CullMode::None;
	};

	struct RenderPipelineDesc
	{
		ShaderSource vertexShader;
		ShaderSource fragmentShader;
	
		PipelineLayout layout;
		// You can have many vertex buffers, for example buffer 0 - positions,
		// buffer 1 - normals, buffer 2 - colors
		std::vector<VertexBufferLayout> vertexBufferLayouts;

		std::vector<ColorTarget> colorTargets;
		std::optional<DepthTarget> depthTarget;

		RasterState rasterState;

	};

	class RenderPipeline
	{
	public:
		RenderPipeline(const RenderPipelineDesc& desc, Device& device);

		// No copies
		RenderPipeline(const RenderPipeline&) = delete;
		RenderPipeline& operator=(const RenderPipeline&) = delete;

		// Allow moves
		RenderPipeline(RenderPipeline&&) = default;
		RenderPipeline& operator=(RenderPipeline&&) = default;

		// Build
		void build(Device& device);

		// Accessors
		wgpu::BindGroupLayout bindGroupLayout(uint32_t index) const;

		// Getters
		const RenderPipelineDesc& desc() const { return desc_; }
		const wgpu::RenderPipeline& handle() const { return pipeline_; }
		const wgpu::PipelineLayout& layout() const { return layout_; }

	private:
		RenderPipelineDesc desc_;

		wgpu::RenderPipeline pipeline_;

		wgpu::PipelineLayout layout_;
		std::vector<wgpu::BindGroupLayout> bindGroupLayouts_;
	};
}