#include "engine/PipelineVariant.hpp"

#include <span>
#include <vector>

#include "core/Hash.hpp"
#include "renderer/ShaderModule.hpp"
#include "engine/RenderCaches.hpp"

namespace engine::variant
{

namespace // anonymous
{

const renderer::ShaderModule& load_shader(renderer::Device& device,
	ShaderModuleCache& shaderModules, const std::filesystem::path& path)
{
	std::size_t seed = 0;
	core::hash::field(seed, path.string());
	const entt::id_type id = core::hash::fold_64_to_32(seed);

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

// Lowers the owning RenderPipelineVariant to a non-owning RenderPipelineDesc.
renderer::RenderPipelineDesc make_desc(const RenderPipelineVariant& variant,
	renderer::Device& device, ShaderModuleCache& shaderModules)
{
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
	BindGroupLayoutCache& bindGroupLayouts,
	PipelineLayoutCache& pipelineLayouts)
{
	const entt::id_type id = layout_id(bindGroupLayoutIds);

	if (!pipelineLayouts.contains(id))
	{
		std::vector<wgpu::BindGroupLayout> bgls;
		bgls.reserve(bindGroupLayoutIds.size());
		for (const entt::id_type bglId : bindGroupLayoutIds)
		{
			bgls.push_back(bindGroupLayouts[bglId]->handle());
		}

		pipelineLayouts.load(
			id,
			device,
			renderer::PipelineLayoutDesc{
				.bindGroupLayouts = bgls
			});
	}

	return *pipelineLayouts[id];
}

// Content hash of everything that affects the pipeline. The label is a debug
// name and is intentionally excluded so it doesn't split otherwise-identical
// pipelines.
entt::id_type hash(const RenderPipelineVariant& variant)
{
	std::size_t seed = 0;

	core::hash::field(seed, variant.vertexShaderPath.string());
	core::hash::field(seed, variant.vertexEntryPoint);

	for (const renderer::VertexBufferLayout& layout : variant.vertexBufferLayouts)
	{
		core::hash::field(seed, layout.stride);
		core::hash::field(seed, layout.stepMode);

		for (const renderer::VertexAttribute& attribute : layout.attributes)
		{
			core::hash::field(seed, attribute.shaderLocation);
			core::hash::field(seed, attribute.format);
			core::hash::field(seed, attribute.offset);
		}
	}

	core::hash::field(seed, variant.fragmentShaderPath.string());
	core::hash::field(seed, variant.fragmentEntryPoint);

	for (const renderer::ColorTargetState& target : variant.colorTargetStates)
	{
		core::hash::field(seed, target.format);
		core::hash::field(seed, target.writeMask);

		if (target.blend)
		{
			core::hash::field(seed, target.blend->color.operation);
			core::hash::field(seed, target.blend->color.srcFactor);
			core::hash::field(seed, target.blend->color.dstFactor);
			core::hash::field(seed, target.blend->alpha.operation);
			core::hash::field(seed, target.blend->alpha.srcFactor);
			core::hash::field(seed, target.blend->alpha.dstFactor);
		}
	}

	for (entt::id_type id : variant.bindGroupLayoutIds)
	{
		core::hash::field(seed, id);
	}

	core::hash::field(seed, variant.topology);
	core::hash::field(seed, variant.cullMode);
	core::hash::field(seed, variant.frontFace);

	if (variant.depthStencilState)
	{
		core::hash::field(seed, variant.depthStencilState->format);
		core::hash::field(seed, variant.depthStencilState->depthWriteEnabled);
		core::hash::field(seed, variant.depthStencilState->depthCompare);
	}

	core::hash::field(seed, variant.sampleCount);

	return core::hash::fold_64_to_32(seed);
}

} // anonymous namespace

const renderer::RenderPipeline& get_or_create(entt::registry& registry,
	const RenderPipelineVariant& variant)
{
	auto& ctx = registry.ctx();
	auto& pipelines = ctx.get<RenderPipelineCache>();

	entt::id_type id = hash(variant);

	if (pipelines.contains(id))
	{
		return *pipelines[id];
	}

	auto& device = ctx.get<renderer::Device>();

	renderer::RenderPipelineDesc desc =
		make_desc(variant, device, ctx.get<ShaderModuleCache>());

	const renderer::PipelineLayout& layout =
		make_layout(variant.bindGroupLayoutIds, device,
			ctx.get<BindGroupLayoutCache>(), ctx.get<PipelineLayoutCache>());

	pipelines.load(id, device, desc, layout);

	return *pipelines[id];
}

void set(wgpu::RenderPassEncoder& pass,
	const RenderPipelineVariant& variant, entt::registry& registry)
{
	pass.SetPipeline(get_or_create(registry, variant).handle());
}

} // namespace engine::variant
