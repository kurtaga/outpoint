#include "engine/IntermediateTargetPlugin.hpp"

#include <array>
#include <memory>

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "renderer/Sampler.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/PipelineVariant.hpp"
#include "engine/BindGroupPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct BlitSource
{
	static constexpr std::array<wgpu::BindGroupLayoutEntry, 2> entries = {
		renderer::bgl::texture_2D(0, wgpu::ShaderStage::Fragment,
			wgpu::TextureSampleType::Float),
		renderer::bgl::sampler(1, wgpu::ShaderStage::Fragment),
	};
};

RenderPipelineVariant blit_variant(wgpu::TextureFormat format)
{
	return RenderPipelineVariant{
		.vertexShaderPath = "assets/shaders/common/blit.wgsl",
		.fragmentShaderPath = "assets/shaders/common/blit.wgsl",
		.colorTargetStates = { { .format = format } },
		.bindGroupLayoutIds = { type::id<BlitSource>() },
		.label = "blit"
	};
}

void create_intermediate(entt::registry& render)
{
	auto& device = render.ctx().get<renderer::Device>();

	for (auto [entity, finalTarget] : render.view<FinalTarget>().each())
	{
		auto* intermediate = render.try_get<IntermediateTarget>(entity);
		if (intermediate &&
			intermediate->texture.width() == finalTarget.width &&
			intermediate->texture.height() == finalTarget.height)
		{
			continue;
		}

		renderer::Texture texture = device.createTexture(renderer::TextureDesc{
			.width = finalTarget.width,
			.height = finalTarget.height,
			.format = wgpu::TextureFormat::RGBA16Float,
			.usage = renderer::TextureUsage::RenderTarget,
			});

		wgpu::TextureView view = texture.createView();

		render.emplace_or_replace<IntermediateTarget>(entity,
			IntermediateTarget{
				.texture = std::move(texture),
				.view = std::move(view)
				});
	}
}

void prepare_blit_inputs(entt::registry& render)
{
	auto& device = render.ctx().get<renderer::Device>();
	auto& samplers = render.ctx().get<SamplerCache>();

	samplers.load(type::id<BlitSource>(), device,
		renderer::sampler::linear_clamp());

	for (auto [entity, intermediate] : render.view<IntermediateTarget>().each())
	{
		auto* inputs = render.try_get<BindGroup<BlitSource>>(entity);
		if (inputs && inputs->entries[0].textureView.Get()
			== intermediate.view.Get())
		{
			continue;
		}

		render.emplace_or_replace<BindGroup<BlitSource>>(entity,
			renderer::bg::texture(0, intermediate.view),
			renderer::bg::sampler(1, *samplers[type::id<BlitSource>()]));
	}
}

void import_intermediate(entt::registry& render)
{
	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (auto [entity, intermediate] : render.view<IntermediateTarget>().each())
	{
		render.emplace_or_replace<RenderGraphIntermediateTarget>(entity,
			graph.resources().import(renderer::RenderGraphTexture{
				.desc = { .format = intermediate.texture.format() },
				.view = intermediate.view,
				.clearColor = intermediate.clearColor }));
	}
}

void add_resolve_pass(entt::registry& render)
{
	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (auto [entity, intermediate, final, inputs] :
		render.view<RenderGraphIntermediateTarget, RenderGraphFinalTarget,
			BindGroup<BlitSource>>().each())
	{
		auto finalColor = std::make_shared<renderer::RenderGraphResource>();

		graph.addPass("intermediate_resolve",
			[&render, entity, finalColor](renderer::RenderGraphBuilder& builder)
			{
				builder.read(
					render.get<RenderGraphIntermediateTarget>(entity).resource);
				*finalColor = builder.write(
					render.get<RenderGraphFinalTarget>(entity).resource);
			},
			[&render, entity, finalColor](renderer::RenderGraphContext& ctx)
			{
				auto pass = ctx.beginRenderPass({ *finalColor });
				variant::set(pass,
					blit_variant(render.get<FinalTarget>(entity).format),
					render);
				pass.SetBindGroup(0,
					render.get<BindGroup<BlitSource>>(entity).instance.handle());
				pass.Draw(3);
				pass.End();
			});
	}
}

} // anonymous namespace

void IntermediateTargetPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderGraphPlugin>() &&
		"IntermediateTargetPlugin requires RenderGraphPlugin");
}

void IntermediateTargetPlugin::build(Engine& engine)
{
	engine.addPlugin(BindGroupPlugin<BlitSource>{});

	engine.addSystem<Render, Prepare, &create_intermediate>();
	engine.addSystem<Render, Prepare, &prepare_blit_inputs>();
	engine.addSystem<Render, PreDraw, &import_intermediate>();
}

void IntermediateTargetPlugin::finish(Engine& engine)
{
	if (engine.hasPlugin<RenderGraphPlugin>())
	{
		engine.addSystem<Render, Draw, &add_resolve_pass>();
	}
}

} // namespace engine
