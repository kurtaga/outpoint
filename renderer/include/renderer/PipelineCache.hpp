#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/BindGroupLayoutCache.hpp"
#include "renderer/PipelineLayoutCache.hpp"
#include "renderer/ShaderSource.hpp"
#include "renderer/ShaderModuleCache.hpp"

namespace renderer
{

struct RenderPipelineDescriptor
{
	std::string label{};

	std::vector<BindGroupLayoutDescriptor> pipelineLayout;

	ShaderSource vertexShaderSource;
	std::string vertexEntryPoint;
	wgpu::VertexStepMode vertexStepMode = wgpu::VertexStepMode::Vertex;
	uint64_t vertexBufferStride = 0;
	std::vector<wgpu::VertexAttribute> vertexAttributes;

	ShaderSource fragmentShaderSource;
	std::string fragmentEntryPoint;
	std::vector<wgpu::ColorTargetState> colorTargetStates;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<wgpu::DepthStencilState> depthStencilState;

	uint32_t sampleCount = 1;

	[[nodiscard]] std::size_t hash() const
	{
		// TODO
		return 0;
	}
};

class PipelineCache
{
public:
	explicit PipelineCache(Device& device)
		: device_(device)
	{
	}

	[[nodiscard]] wgpu::BindGroupLayout getOrCreateBindGroupLayout(
		const BindGroupLayoutDescriptor& desc);

	[[nodiscard]] wgpu::RenderPipeline getOrCreateRenderPipeline(
		const RenderPipelineDescriptor& desc);

private:
	Device& device_;

	ShaderModuleCache shaderModuleCache_;
	BindGroupLayoutCache bindGroupLayoutCache_;
	PipelineLayoutCache pipelineLayoutCache_;

	std::unordered_map<size_t, wgpu::RenderPipeline> renderPipelines_;
	std::unordered_map<size_t, wgpu::ComputePipeline> computePipelines_;
};

} // namespace renderer
