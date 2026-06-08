#pragma once

#include <optional>
#include <string_view>
#include <vector>
#include <filesystem>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderPipeline.hpp"

namespace engine
{

struct RenderPipelineVariant
{
	std::filesystem::path vertexShaderPath;
	std::string_view vertexEntryPoint = "vertex";
	std::vector<renderer::VertexBufferLayout> vertexBufferLayouts;

	std::filesystem::path fragmentShaderPath;
	std::string_view fragmentEntryPoint = "fragment";
	std::vector<renderer::ColorTargetState> colorTargetStates = {
		{ wgpu::TextureFormat::RGBA16Float }
	};

	std::vector<entt::id_type> bindGroupLayoutIds; // cache ids

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<renderer::DepthStencilState> depthStencilState = std::nullopt;

	uint32_t sampleCount = 1;

	std::string_view label = "unnamed";
};

namespace variant
{

const renderer::RenderPipeline& pipeline(const RenderPipelineVariant& variant,
	entt::registry& registry);

void set(const wgpu::RenderPassEncoder& pass,
	const RenderPipelineVariant& variant, entt::registry& registry);

} // namespace variant

} // namespace engine
