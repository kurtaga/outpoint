#pragma once

#include <vector>
#include <optional>
#include <cstdint>
#include <string_view>

#include "renderer/Device.hpp"
#include "engine/Assets.hpp"

namespace engine
{

struct RenderPipelineKey
{
	std::vector<renderer::BindGroupLayout> bindGroupLayouts;

	std::filesystem::path vertexShaderPath;
	std::string_view vertexEntryPoint = "vertex";
	std::vector<renderer::VertexBufferLayout> vertexBufferLayouts;

	std::filesystem::path fragmentShaderPath;
	std::string_view fragmentEntryPoint = "fragment";
	std::vector<renderer::ColorTargetState> colorTargetStates;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<renderer::DepthStencilState> depthStencilState = std::nullopt;

	uint32_t sampleCount = 1;

	std::string_view label{};

	[[nodiscard]] size_t hash() const;
};

class Pipelines
{
public:
	Pipelines(renderer::Device& device)
		: device_(device)
	{
	}

	[[nodiscard]] renderer::RenderPipeline& load(RenderPipelineKey key);

private:
	renderer::Device& device_;

	Assets<renderer::WgslSource> wgslAssets;

	std::unordered_map<size_t, renderer::RenderPipeline> renderPipelines;
};

} // namespace engine

