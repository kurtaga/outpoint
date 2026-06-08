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

const renderer::ShaderModule& load_shader(const std::filesystem::path& path,
	renderer::Device& device, ShaderModuleCache& shaderModules)
{
	// Hash the path.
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
renderer::RenderPipelineDesc make_pipeline_desc(
	const RenderPipelineVariant& variant, renderer::Device& device,
	ShaderModuleCache& shaderModules)
{
	std::optional<renderer::FragmentState> fragment = std::nullopt;
	if (!variant.colorTargetStates.empty())
	{
		fragment = renderer::FragmentState{
			.shaderModule =
				&load_shader(variant.fragmentShaderPath, device, shaderModules),
			.entryPoint = variant.fragmentEntryPoint,
			.targets = variant.colorTargetStates
		};
	}

	return renderer::RenderPipelineDesc{
		.vertex = {
			.shaderModule =
				&load_shader(variant.vertexShaderPath, device, shaderModules),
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

const renderer::PipelineLayout& make_pipeline_layout(
	std::span<const entt::id_type> bindGroupLayoutIds, renderer::Device& device,
	BindGroupLayoutCache& bindGroupLayouts,
	PipelineLayoutCache& pipelineLayouts)
{
	// Hash bind group layout cache ids,
	// as they uniquely define the pipeline layout.
	std::size_t seed = 0;
	for (auto id : bindGroupLayoutIds)
	{
		core::hash::field(seed, id);
	}

	const entt::id_type id = core::hash::fold_64_to_32(seed);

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

// Content hash of everything that affects the pipeline.
// The label is a debug name and is intentionally excluded
// so it doesn't split otherwise-identical pipelines.
entt::id_type hash(const RenderPipelineVariant& variant)
{
	std::size_t seed = 0;

	core::hash::field(seed, variant.vertexShaderPath.string());
	core::hash::field(seed, variant.vertexEntryPoint);

	for (const auto& [stride, stepMode, attributes] :
		variant.vertexBufferLayouts)
	{
		core::hash::field(seed, stride);
		core::hash::field(seed, stepMode);

		for (const auto&[shaderLocation, format, offset] : attributes)
		{
			core::hash::field(seed, shaderLocation);
			core::hash::field(seed, format);
			core::hash::field(seed, offset);
		}
	}

	core::hash::field(seed, variant.fragmentShaderPath.string());
	core::hash::field(seed, variant.fragmentEntryPoint);

	for (const auto& [format, blend, writeMask] : variant.colorTargetStates)
	{
		core::hash::field(seed, format);
		core::hash::field(seed, writeMask);

		if (blend)
		{
			core::hash::field(seed, blend->color.operation);
			core::hash::field(seed, blend->color.srcFactor);
			core::hash::field(seed, blend->color.dstFactor);
			core::hash::field(seed, blend->alpha.operation);
			core::hash::field(seed, blend->alpha.srcFactor);
			core::hash::field(seed, blend->alpha.dstFactor);
		}
	}

	for (const entt::id_type id : variant.bindGroupLayoutIds)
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

const renderer::RenderPipeline& pipeline(const RenderPipelineVariant& variant,
	entt::registry& registry)
{
	auto& ctx = registry.ctx();
	auto& pipelines = ctx.get<RenderPipelineCache>();

	const entt::id_type id = hash(variant);

	if (pipelines.contains(id))
	{
		return *pipelines[id];
	}

	auto& device = ctx.get<renderer::Device>();

	renderer::RenderPipelineDesc pipelineDesc =
		make_pipeline_desc(variant, device, ctx.get<ShaderModuleCache>());

	const renderer::PipelineLayout& pipelineLayout =
		make_pipeline_layout(variant.bindGroupLayoutIds, device,
			ctx.get<BindGroupLayoutCache>(), ctx.get<PipelineLayoutCache>());

	pipelines.load(id, device, pipelineDesc, pipelineLayout);

	return *pipelines[id];
}

void set(const wgpu::RenderPassEncoder& pass,
	const RenderPipelineVariant& variant, entt::registry& registry)
{
	pass.SetPipeline(pipeline(variant, registry).handle());
}

} // namespace engine::variant
