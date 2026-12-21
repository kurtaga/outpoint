#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace graphics
{

struct BindGroupDescriptor
{
	std::string_view label;
	wgpu::BindGroupLayout layout;
	std::span<const wgpu::BindGroupEntry> entries;
};

struct BindGroupLayoutDescriptor
{
	std::string_view label;
	std::vector<wgpu::BindGroupLayoutEntry> entries;
};

namespace layout_entry
{

[[nodiscard]] constexpr wgpu::BindGroupLayoutEntry storage(
	std::uint32_t binding, wgpu::ShaderStage visibility,
	bool isReadOnly = false, std::uint64_t minBindingSize = 0,
	bool hasDynamicOffset = false)
{
	return wgpu::BindGroupLayoutEntry{
		.binding = binding,
		.visibility = visibility,
		.buffer =
			wgpu::BufferBindingLayout{
				.type = isReadOnly ? wgpu::BufferBindingType::ReadOnlyStorage
								   : wgpu::BufferBindingType::Storage,
				.hasDynamicOffset = hasDynamicOffset,
				.minBindingSize = minBindingSize,
			},
	};
}

[[nodiscard]] constexpr wgpu::BindGroupLayoutEntry uniform(
	std::uint32_t binding, wgpu::ShaderStage visibility,
	std::uint64_t minBindingSize = 0, bool hasDynamicOffset = false)
{
	return wgpu::BindGroupLayoutEntry{
		.binding = binding,
		.visibility = visibility,
		.buffer =
			wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::Uniform,
				.hasDynamicOffset = hasDynamicOffset,
				.minBindingSize = minBindingSize,
			},
	};
}

[[nodiscard]] constexpr wgpu::BindGroupLayoutEntry texture(
	std::uint32_t binding, wgpu::ShaderStage visibility,
	wgpu::TextureSampleType sampleType = wgpu::TextureSampleType::Float,
	wgpu::TextureViewDimension viewDimension = wgpu::TextureViewDimension::e2D)
{
	return wgpu::BindGroupLayoutEntry{
		.binding = binding,
		.visibility = visibility,
		.texture =
			wgpu::TextureBindingLayout{
				.sampleType = sampleType,
				.viewDimension = viewDimension,
			},
	};
}

[[nodiscard]] constexpr wgpu::BindGroupLayoutEntry sampler(
	std::uint32_t binding, wgpu::ShaderStage visibility,
	wgpu::SamplerBindingType type = wgpu::SamplerBindingType::Filtering)
{
	return wgpu::BindGroupLayoutEntry{
		.binding = binding,
		.visibility = visibility,
		.sampler =
			wgpu::SamplerBindingLayout{
				.type = type,
			},
	};
}

} // namespace layout_entry

struct ShaderModuleDescriptor
{
	std::string_view label;
	std::string code;
};

struct PipelineLayoutDescriptor
{
	std::string_view label;
	std::vector<wgpu::BindGroupLayout> bindGroupLayouts;
};

struct ColorTargetState
{
	wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
	std::optional<wgpu::BlendState> blend;
	wgpu::ColorWriteMask writeMask = wgpu::ColorWriteMask::All;
};

struct VertexBufferLayout
{
	wgpu::VertexStepMode stepMode = wgpu::VertexStepMode::Vertex;
	std::uint64_t arrayStride = 0;
	std::vector<wgpu::VertexAttribute> attributes;
};

template<typename ShaderType>
struct VertexState
{
	ShaderType shader;
	std::string_view entryPoint;
	std::vector<VertexBufferLayout> buffers;
	std::vector<wgpu::ConstantEntry> constants;
};

template<typename ShaderType>
struct FragmentState
{
	ShaderType shader;
	std::string_view entryPoint;
	std::vector<ColorTargetState> colorTargets;
	std::vector<wgpu::ConstantEntry> constants;
};

template<typename LayoutType, typename ShaderType>
struct BasicRenderPipelineDescriptor
{
	std::string_view label;

	LayoutType layout;

	VertexState<ShaderType> vertex;
	std::optional<FragmentState<ShaderType>> fragment;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<wgpu::DepthStencilState> depthStencilState;

	std::uint32_t sampleCount = 1;
};

template<typename LayoutType, typename ShaderType>
struct BasicComputePipelineDescriptor
{
	std::string_view label;

	LayoutType layout;

	ShaderType shader;
	std::string_view entryPoint;
	std::vector<wgpu::ConstantEntry> constants;
};

using RenderPipelineDescriptor =
	BasicRenderPipelineDescriptor<wgpu::PipelineLayout, wgpu::ShaderModule>;
using ComputePipelineDescriptor =
	BasicComputePipelineDescriptor<wgpu::PipelineLayout, wgpu::ShaderModule>;

} // namespace graphics
