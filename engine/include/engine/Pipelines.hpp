#pragma once

#include <vector>
#include <optional>
#include <cstdint>
#include <string_view>

#include "graphics/Device.hpp"
#include "engine/Assets.hpp"

namespace engine
{

struct RenderPipelineKey
{
	std::vector<graphics::BindGroupLayout> bindGroupLayouts;

	std::filesystem::path vertexShaderPath;
	std::string_view vertexEntryPoint = "vertex";
	std::vector<graphics::VertexBufferLayout> vertexBufferLayouts;

	std::filesystem::path fragmentShaderPath;
	std::string_view fragmentEntryPoint = "fragment";
	std::vector<graphics::ColorTargetState> colorTargetStates;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<graphics::DepthStencilState> depthStencilState = std::nullopt;

	uint32_t sampleCount = 1;

	std::string_view label{};

	[[nodiscard]] size_t hash() const;
};

class Pipelines
{
public:
	Pipelines(graphics::Device& device)
		: device_(device)
	{
	}

	[[nodiscard]] graphics::RenderPipeline& load(RenderPipelineKey key);

private:
	graphics::Device& device_;

	Assets<graphics::WgslSource> wgslAssets;

	std::unordered_map<size_t, graphics::RenderPipeline> renderPipelines;
};

} // namespace engine

