#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class ShaderModule;

// Vertex attribute within a buffer.
struct VertexAttribute
{
	uint32_t shaderLocation;          // @location(N) in shader
	wgpu::VertexFormat format;        // Float32x3, Float32x2, etc.
	uint64_t offset;                  // byte offset within vertex
};

// Layout of a single vertex buffer.
// Non-owning view - caller must keep attributes alive during creation.
struct VertexBufferLayout
{
	uint64_t stride; // bytes per vertex
	wgpu::VertexStepMode stepMode = wgpu::VertexStepMode::Vertex;
	std::span<const VertexAttribute> attributes;
};

// Vertex shader stage.
// Non-owning view - caller must keep data alive during creation.
struct VertexState
{
	const ShaderModule* module = nullptr;
	std::string_view entryPoint = "vs_main";
	std::span<const VertexBufferLayout> buffers;
};

// Blend component (for color or alpha).
struct BlendComponent
{
	wgpu::BlendOperation operation = wgpu::BlendOperation::Add;
	wgpu::BlendFactor srcFactor = wgpu::BlendFactor::One;
	wgpu::BlendFactor dstFactor = wgpu::BlendFactor::Zero;
};

// Full blend state for a color target.
struct BlendState
{
	BlendComponent color;
	BlendComponent alpha;
};

// Common blend presets.
namespace blend
{

inline BlendState alpha_blend()
{
	return {
		.color = {
			.operation = wgpu::BlendOperation::Add,
			.srcFactor = wgpu::BlendFactor::SrcAlpha,
			.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
		},
		.alpha = {
			.operation = wgpu::BlendOperation::Add,
			.srcFactor = wgpu::BlendFactor::One,
			.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
		}
	};
}

inline BlendState additive()
{
	return {
		.color = {
			.operation = wgpu::BlendOperation::Add,
			.srcFactor = wgpu::BlendFactor::One,
			.dstFactor = wgpu::BlendFactor::One,
		},
		.alpha = {
			.operation = wgpu::BlendOperation::Add,
			.srcFactor = wgpu::BlendFactor::One,
			.dstFactor = wgpu::BlendFactor::One,
		}
	};
}

inline BlendState premultiplied_alpha()
{
	return {
		.color = {
			.operation = wgpu::BlendOperation::Add,
			.srcFactor = wgpu::BlendFactor::One,
			.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
		},
		.alpha = {
			.operation = wgpu::BlendOperation::Add,
			.srcFactor = wgpu::BlendFactor::One,
			.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
		}
	};
}

} // namespace blend

// Single color attachment output.
struct ColorTargetState
{
	wgpu::TextureFormat format;
	std::optional<BlendState> blend = std::nullopt;
	wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
};

// Fragment shader stage (technically optional - depth only passes).
// Non-owning view - caller must keep data alive during creation.
struct FragmentState
{
	const ShaderModule* module = nullptr;
	std::string_view entryPoint = "fs_main";
	std::span<const ColorTargetState> targets;
};

// Depth/stencil configuration.
struct DepthStencilState
{
	wgpu::TextureFormat format;
	bool depthWriteEnabled = true;
	wgpu::CompareFunction depthCompare = wgpu::CompareFunction::Less;
	// Stencil ops can be added if needed.
};

// Full render pipeline descriptor.
// Non-owning view - caller must keep all referenced data alive during creation.
struct RenderPipelineDesc
{
	// Required.
	VertexState vertex;

	// Optional (omit for depth-only passes like shadow maps).
	std::optional<FragmentState> fragment;

	// Primitive assembly.
	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;

	// Optional depth/stencil.
	std::optional<DepthStencilState> depthStencil;

	// Multisampling.
	uint32_t sampleCount = 1;

	std::string_view label = {};
};

// Thin wrapper around wgpu::RenderPipeline.
// Created via Device::createRenderPipeline().
class RenderPipeline
{
public:
	RenderPipeline() = default;
	RenderPipeline(wgpu::RenderPipeline handle, std::string label);
	~RenderPipeline();

	// Non-copyable.
	RenderPipeline(const RenderPipeline& other) = delete;
	RenderPipeline& operator=(const RenderPipeline& other) = delete;

	// Moveable.
	RenderPipeline(RenderPipeline&& other) noexcept;
	RenderPipeline& operator=(RenderPipeline&& other) noexcept;

	explicit operator bool() const { return static_cast<bool>(pipeline_); }

	// Getters
	[[nodiscard]] wgpu::RenderPipeline& handle() { return pipeline_; }
	[[nodiscard]] const wgpu::RenderPipeline& handle() const { return pipeline_; }
	[[nodiscard]] const std::string& label() const { return label_; }

private:
	wgpu::RenderPipeline pipeline_;
	std::string label_;
};

} // namespace renderer
