#pragma once

#include <vector>
#include <optional>
#include <cstdint>
#include <string_view>

#include "graphics/Device.hpp"
#include "engine/Assets.hpp"

namespace engine
{

struct RenderPipelineDescriptor
{
	std::string_view label;

	std::vector<graphics::BindGroupLayoutDescriptor> layoutDescriptors;

	std::string_view shaderPath;

	std::string_view vertexEntryPoint;
	wgpu::VertexStepMode vertexStepMode = wgpu::VertexStepMode::Vertex;
	uint64_t vertexBufferStride = 0;
	std::vector<wgpu::VertexAttribute> vertexAttributes;

	std::string_view fragmentEntryPoint;
	std::vector<wgpu::ColorTargetState> colorTargetStates;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<wgpu::DepthStencilState> depthStencilState;

	uint32_t sampleCount = 1;
};

class RenderPipeline
{
public:
	RenderPipeline(RenderPipelineDescriptor descriptor)
		: descriptor_(descriptor)
	{
	}

	graphics::CachedRenderPipelineId specialize(PipelineKey key)
	{

	}

private:
	RenderPipelineDescriptor descriptor_;
};

struct DefaultRenderPipelineVariant

template<typename RenderPipelineVariant>
class RenderPipelineFamily
{

};
} // namespace engine

