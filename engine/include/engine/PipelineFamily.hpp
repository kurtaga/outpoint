#pragma once

#include <optional>
#include <string_view>
#include <vector>
#include <filesystem>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "core/Hash.hpp"
#include "renderer/RenderPipeline.hpp"
#include "engine/RenderCaches.hpp"

namespace engine
{

struct RenderPipelineVariant;

// PipelineFamily is a static configuration that produces pipeline variants
// when specialized with a small (varying) Key.
// It consists of three parts:
//  - Key: the dynamic part that varies per use (e.g. color format)
//  - hash(Key): hashes that dynamic part into an id used in cache
//  - specialize(Key): creates a PipelineVariant
template <typename Family>
concept RenderPipelineFamily = requires(typename Family::Key key)
{
	{ Family::hash(key) } -> std::convertible_to<entt::id_type>;
	{ Family::specialize(key) } -> std::convertible_to<RenderPipelineVariant>;
};

// PipelineVariant is an engine-level (owning) pipeline description.
struct RenderPipelineVariant
{
	std::filesystem::path vertexShaderPath;
	std::string_view vertexEntryPoint = "vertex";
	std::vector<renderer::VertexBufferLayout> vertexBufferLayouts;

	std::filesystem::path fragmentShaderPath;
	std::string_view fragmentEntryPoint = "fragment";
	std::vector<renderer::ColorTargetState> colorTargetStates;

	std::vector<entt::id_type> bindGroupLayoutIds;

	wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList;
	wgpu::CullMode cullMode = wgpu::CullMode::None;
	wgpu::FrontFace frontFace = wgpu::FrontFace::CCW;
	std::optional<renderer::DepthStencilState> depthStencilState = std::nullopt;

	uint32_t sampleCount = 1;

	std::string_view label = "unnamed";
};

namespace pipeline
{

namespace detail
{

template <RenderPipelineFamily Family>
entt::id_type hash(const typename Family::Key& key)
{
	std::size_t seed = 0;
	// Include family type into the hash.
	core::hash::field(seed, entt::type_hash<Family>::value());
	core::hash::field(seed, Family::hash(key));

	return core::hash::fold_64_to_32(seed);
}

const renderer::RenderPipeline& build(entt::id_type pipelineId,
	const RenderPipelineVariant& variant, renderer::Device& device,
	RenderPipelineCache& pipelines, ShaderModuleCache& shaderModules,
	BindGroupLayoutCache& bindGroupLayouts, PipelineLayoutCache& layouts);

} // namespace detail

template <RenderPipelineFamily Family>
const renderer::RenderPipeline& get_or_create(const typename Family::Key& key,
	renderer::Device& device, RenderPipelineCache& pipelines,
	ShaderModuleCache& shaderModules, BindGroupLayoutCache& bindGroupLayouts,
	PipelineLayoutCache& layouts)
{
	entt::id_type pipelineId = detail::hash<Family>(key);

	if (pipelines.contains(pipelineId))
	{
		return *pipelines[pipelineId];
	}

	RenderPipelineVariant pipelineVariant = Family::specialize(key);

	return detail::build(pipelineId, pipelineVariant, device, pipelines,
		shaderModules, bindGroupLayouts, layouts);
}

// Convenience: pull the device + caches from the registry context.
template <RenderPipelineFamily Family>
const renderer::RenderPipeline& get_or_create(entt::registry& registry,
	const typename Family::Key& key)
{
	auto& ctx = registry.ctx();
	return get_or_create<Family>(key,
		ctx.get<renderer::Device>(),
		ctx.get<RenderPipelineCache>(),
		ctx.get<ShaderModuleCache>(),
		ctx.get<BindGroupLayoutCache>(),
		ctx.get<PipelineLayoutCache>());
}

} // namespace pipeline

} // namespace engine
