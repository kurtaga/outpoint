#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Cache.hpp"
#include "graphics/Descriptors.hpp"

namespace graphics
{

class Device;

struct RenderPipelineKey
{
	std::string_view label;

	std::vector<BindGroupLayoutDescriptor> bindGroupLayouts;

	ShaderSourceDescriptor vertexShaderSource;
	std::string_view vertexEntryPoint;
	wgpu::VertexStepMode vertexStepMode = wgpu::VertexStepMode::Vertex;
	uint64_t vertexBufferStride = 0;
	std::vector<wgpu::VertexAttribute> vertexAttributes;

	ShaderSourceDescriptor fragmentShaderSource;
	std::string_view fragmentEntryPoint;
	std::vector<wgpu::ColorTargetState> colorTargetStates;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<wgpu::DepthStencilState> depthStencilState;

	uint32_t sampleCount = 1;
};

struct ShaderModuleLoader
{
	[[nodiscard]] wgpu::ShaderModule operator()(
		const ShaderSourceDescriptor& source, Device& device) const;
};

struct BindGroupLayoutLoader
{
	[[nodiscard]] wgpu::BindGroupLayout operator()(
		const BindGroupLayoutDescriptor& desc, Device& device) const;
};

using CachedBindGroupLayoutId =
	core::Cache<wgpu::BindGroupLayout, BindGroupLayoutLoader>::Id;

struct PipelineLayoutKey
{
	std::vector<CachedBindGroupLayoutId> bindGroupLayouts;
};

struct PipelineLayoutLoader
{
	[[nodiscard]] wgpu::PipelineLayout operator()(
		const PipelineLayoutKey& key, Device& device,
		const PipelineLayoutDescriptor& descriptor) const;
};

struct RenderPipelineLoader
{
	[[nodiscard]] wgpu::RenderPipeline operator()(
		const RenderPipelineKey& key, Device& device,
		const wgpu::PipelineLayout& pipelineLayout,
		const wgpu::ShaderModule& vertexModule,
		const wgpu::ShaderModule& fragmentModule) const;
};

using CachedRenderPipelineId =
	core::Cache<wgpu::RenderPipeline, RenderPipelineLoader>::Id;

class PipelineCache
{
public:
	explicit PipelineCache(Device& device)
		: device_(device)
	{
	}

	[[nodiscard]] CachedBindGroupLayoutId load(
		const BindGroupLayoutDescriptor& desc);

	[[nodiscard]] const wgpu::BindGroupLayout& operator[](
		CachedBindGroupLayoutId id) const;

	[[nodiscard]] CachedRenderPipelineId load(const RenderPipelineKey& key);

	[[nodiscard]] const wgpu::RenderPipeline& operator[](
		CachedRenderPipelineId id) const;

private:
	Device& device_;

	core::Cache<wgpu::ShaderModule, ShaderModuleLoader> shaderModules_;
	core::Cache<wgpu::BindGroupLayout, BindGroupLayoutLoader> bindGroupLayouts_;
	core::Cache<wgpu::PipelineLayout, PipelineLayoutLoader> pipelineLayouts_;
	core::Cache<wgpu::RenderPipeline, RenderPipelineLoader> renderPipelines_;
};

} // namespace graphics

template<>
struct std::hash<graphics::ShaderSourceDescriptor>
{
	std::size_t operator()(
		const graphics::ShaderSourceDescriptor& source) const;
};

template<>
struct std::hash<graphics::BindGroupLayoutDescriptor>
{
	std::size_t operator()(
		const graphics::BindGroupLayoutDescriptor& desc) const;
};

template<>
struct std::hash<graphics::PipelineLayoutKey>
{
	std::size_t operator()(const graphics::PipelineLayoutKey& key) const;
};

template<>
struct std::hash<graphics::RenderPipelineKey>
{
	std::size_t operator()(const graphics::RenderPipelineKey& key) const;
};
