#include "engine/IntermediateTargetPlugin.hpp"

#include <array>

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

struct BlitInput
{
	static constexpr std::array<wgpu::BindGroupLayoutEntry, 2> entries = {
		renderer::bgl::texture_2D(0, wgpu::ShaderStage::Fragment,
			wgpu::TextureSampleType::Float),
		renderer::bgl::sampler(1, wgpu::ShaderStage::Fragment),
	};
};

struct BlitPassResources
{
	renderer::RenderGraphResource color;
};

RenderPipelineVariant blit_variant(wgpu::TextureFormat format)
{
	return RenderPipelineVariant{
		.vertexShaderPath = "assets/shaders/common/blit.wgsl",
		.fragmentShaderPath = "assets/shaders/common/blit.wgsl",
		.colorTargetStates = { { .format = format } },
		.bindGroupLayoutIds = { type::id<BlitInput>() },
		.label = "blit"
	};
}

void prepare_intermediate_target(entt::registry& render)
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

void prepare_blit_bind_group(entt::registry& render)
{
	for (auto [entity, intermediate] : render.view<IntermediateTarget>().each())
	{
		auto* inputs = render.try_get<BindGroup<BlitInput>>(entity);
		if (inputs && inputs->entries[0].textureView.Get()
			== intermediate.view.Get())
		{
			continue;
		}

		render.emplace_or_replace<BindGroup<BlitInput>>(entity,
			renderer::bg::texture(0, intermediate.view),
			renderer::bg::sampler(1,
				sampler::get(render, renderer::sampler::linear_clamp())));
	}
}

void import_intermediate(entt::registry& render)
{
	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (auto [entity, intermediate] : render.view<IntermediateTarget>().each())
	{
		render.emplace_or_replace<RenderGraphIntermediateTarget>(entity,
			graph.resources().import(renderer::RenderGraphTexture{
				.view = intermediate.view,
				.clearColor = intermediate.clearColor }));
	}
}

void add_blit_pass(entt::registry& render)
{
	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (entt::entity entity :
		render.view<RenderGraphIntermediateTarget, RenderGraphFinalTarget,
			BindGroup<BlitInput>>())
	{
		graph.addPass("blit",
			[&](renderer::RenderGraphBuilder& builder)
			{
				auto& resources =
					render.emplace_or_replace<BlitPassResources>(entity);

				builder.read(
					render.get<RenderGraphIntermediateTarget>(entity).resource);
				resources.color = builder.write(
					render.get<RenderGraphFinalTarget>(entity).resource);
			},
			[&, entity](renderer::RenderGraphContext& ctx)
			{
				auto& resources = render.get<BlitPassResources>(entity);

				auto pass = ctx.beginRenderPass({ resources.color });
				variant::set(pass,
					blit_variant(render.get<FinalTarget>(entity).format),
					render);
				bind::group<BlitInput>(pass, 0, { render, entity });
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
	engine.addPlugin(BindGroupPlugin<BlitInput>{});

	engine.addSystem<Render, Prepare, &prepare_intermediate_target>();
	engine.addSystem<Render, Prepare, &prepare_blit_bind_group>();
	engine.addSystem<Render, PreDraw, &import_intermediate>();
}

void IntermediateTargetPlugin::finish(Engine& engine)
{

	if (engine.hasPlugin<RenderGraphPlugin>())
	{
		// Registered in finish so the resolve pass
		// is added after every other pass.
		engine.addSystem<Render, Draw, &add_blit_pass>();
	}
}

} // namespace engine