#include "engine/PipelineFamily.hpp"

#include "renderer/ShaderModule.hpp"

namespace engine::pipeline
{

namespace // anonymous
{

const renderer::ShaderModule& load_shader(renderer::Device& device,
	ShaderModuleCache& shaderModules, const std::filesystem::path& path)
{
	std::size_t seed = 0;
	core::hash::field(seed, path.string());
	entt::id_type id = core::hash::fold_64_to_32(seed);

	if (!shaderModules.contains(id))
	{
		shaderModules.load(id, device,
			renderer::ShaderModuleDesc{
				.source = renderer::shader::load(path),
				.label = path.c_str()
			});
	}

	return *shaderModules[id];
}

// Lowers the owning PipelineVariant to a non-owning RenderPipelineDesc.
renderer::RenderPipelineDesc make_desc(const RenderPipelineVariant& variant,
	renderer::Device& device, ShaderModuleCache& shaderModules)
{
	// Fragment is optional (for example omit in depth-only pass).
	std::optional<renderer::FragmentState> fragment = std::nullopt;
	if (!variant.colorTargetStates.empty())
	{
		fragment = renderer::FragmentState{
			.shaderModule =
				&load_shader(device, shaderModules, variant.fragmentShaderPath),
			.entryPoint = variant.fragmentEntryPoint,
			.targets = variant.colorTargetStates
		};
	}

	return renderer::RenderPipelineDesc{
		.vertex = {
			.shaderModule =
				&load_shader(device, shaderModules, variant.vertexShaderPath),
			.entryPoint = variant.vertexEntryPoint,
			.bufferLayouts = variant.vertexBufferLayouts
		},
		.fragment = fragment,
		.topology = variant.topology,
		.cullMode = variant.cullMode,
		.frontFace = variant.frontFace,
		.depthStencil = variant.depthStencilState,
		.sampleCount = variant.sampleCount,
		.label = variant.label
	};
}

// Pipeline layouts are identified by their ordered set of bind group layouts.
entt::id_type layout_id(std::span<const entt::id_type> bindGroupLayoutIds)
{
	std::size_t seed = 0;
	for (auto id : bindGroupLayoutIds)
	{
		core::hash::field(seed, id);
	}

	return core::hash::fold_64_to_32(seed);
}

const renderer::PipelineLayout& make_layout(
	std::span<const entt::id_type> bindGroupLayoutIds, renderer::Device& device,
	BindGroupLayoutCache& bindGroupLayouts, PipelineLayoutCache& layouts)
{
	entt::id_type id = layout_id(bindGroupLayoutIds);

	if (!layouts.contains(id))
	{
		std::vector<wgpu::BindGroupLayout> bgls;
		bgls.reserve(bindGroupLayoutIds.size());
		for (entt::id_type bglId : bindGroupLayoutIds)
		{
			bgls.push_back(bindGroupLayouts[bglId]->handle());
		}

		layouts.load(id, device,
			renderer::PipelineLayoutDesc{
				.bindGroupLayouts = bgls
			});
	}

	return *layouts[id];
}

} // anonymous namespace

namespace detail
{

const renderer::RenderPipeline& build(entt::id_type pipelineId,
	const RenderPipelineVariant& variant, renderer::Device& device,
	RenderPipelineCache& pipelines, ShaderModuleCache& shaderModules,
	BindGroupLayoutCache& bindGroupLayouts, PipelineLayoutCache& layouts)
{
	renderer::RenderPipelineDesc desc =
		make_desc(variant, device, shaderModules);

	const renderer::PipelineLayout& layout =
		make_layout(variant.bindGroupLayoutIds, device,
			bindGroupLayouts, layouts);

	pipelines.load(pipelineId, device, desc, layout);

	return *pipelines[pipelineId];
}

} // namespace detail

} // namespace engine::pipeline
