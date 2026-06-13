#include "engine/RenderGraphTargetsPlugin.hpp"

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

renderer::RenderGraphResource RenderGraphIntermediateTarget::write(
	renderer::RenderGraphBuilder& builder)
{
	auto& color = resources[current];
	color = builder.write(color);

	return color;
}

std::pair<renderer::RenderGraphResource, renderer::RenderGraphResource>
	RenderGraphIntermediateTarget::readWrite(renderer::RenderGraphBuilder& builder)
{
	const renderer::RenderGraphResource source =
		builder.read(resources[current]);

	current ^= 1; // bitwise XOR (flip between 0 and 1)

	resources[current] = builder.write(resources[current]);

	return { source, resources[current] };
}

renderer::RenderGraphResource RenderGraphIntermediateTarget::read(
	renderer::RenderGraphBuilder& builder)
{
	return builder.read(resources[current]);
}

renderer::RenderGraphResource RenderGraphDepthTarget::write(
	renderer::RenderGraphBuilder& builder)
{
	resource = builder.write(resource);

	return resource;
}

renderer::RenderGraphResource RenderGraphDepthTarget::read(
	renderer::RenderGraphBuilder& builder)
{
	return builder.read(resource);
}

namespace // anonymous
{

struct BlitInput
{
	static constexpr std::array<wgpu::BindGroupLayoutEntry, 2> layoutEntries = {
		renderer::bgl::texture_2d(0, wgpu::ShaderStage::Fragment,
			wgpu::TextureSampleType::Float),
		renderer::bgl::sampler(1, wgpu::ShaderStage::Fragment),
	};
};

} // namespace anoynmous

namespace bind
{

template <>
struct Binder<BlitInput>
{
	static void set(wgpu::RenderPassEncoder& pass, uint32_t slot,
		entt::registry& render, const wgpu::TextureView& source)
	{
		auto& device = render.ctx().get<renderer::Device>();
		auto& layouts = render.ctx().get<BindGroupLayoutCache>();

		const std::array entries = {
			renderer::bg::texture(0, source),
			renderer::bg::sampler(1, sampler::get(render,
				renderer::sampler::linear_clamp())),
		};

		renderer::BindGroup group = device.createBindGroup(
			*layouts[type::id<BlitInput>()],
			renderer::BindGroupDesc{
				.entries = entries,
				.label = "blit_input" });

		pass.SetBindGroup(slot, group.handle(), 0, nullptr);
	}
};

} // namespace bind

namespace // anonymous
{

RenderPipelineVariant variant(const wgpu::TextureFormat format)
{
	return RenderPipelineVariant{
		.vertexShaderPath = "assets/shaders/post_process/blit.wgsl",
		.fragmentShaderPath = "assets/shaders/post_process/blit.wgsl",
		.colorTargetStates = { { .format = format } },
		.bindGroupLayoutIds = { type::id<BlitInput>() },
		.label = "blit"
	};
}

} // anonymous namespace

namespace // anonymous
{

// Declare transient textures.
// TODO: actually allocate transient textures in render graph only when
// they are actually written to.
void create_targets(entt::registry& render)
{
	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (auto [entity, finalTarget] : render.view<FinalTarget>().each())
	{
		render.emplace_or_replace<RenderGraphFinalTarget>(entity,
			graph.import(renderer::RenderGraphTexture{
				.desc = {
					.format = finalTarget.format,
				},
				.view = finalTarget.view }, "final"));

		const renderer::TextureDesc desc{
			.width = finalTarget.width,
			.height = finalTarget.height,
			.format = INTERMEDIATE_FORMAT,
			.usage = renderer::TextureUsage::RenderTarget,
		};

		render.emplace_or_replace<RenderGraphIntermediateTarget>(entity,
			RenderGraphIntermediateTarget{
				.resources = {
					graph.create(renderer::RenderGraphTexture{ .desc = desc }),
					graph.create(renderer::RenderGraphTexture{ .desc = desc }),
				}});

		render.emplace_or_replace<RenderGraphDepthTarget>(entity,
			graph.create(renderer::RenderGraphTexture{
				.desc = {
					.width = finalTarget.width,
					.height = finalTarget.height,
					.format = wgpu::TextureFormat::Depth32Float,
					.usage = renderer::TextureUsage::DepthStencil,
				},
				.clearDepth = 1.0f }, "depth"));
	}
}

void add_blit_pass(entt::registry& render)
{
	struct PassData
	{
		renderer::RenderGraphResource from;
		renderer::RenderGraphResource to;
	};

	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (entt::entity entity :
		render.view<RenderGraphIntermediateTarget, RenderGraphFinalTarget>())
	{
		graph.addPass<PassData>("blit",
			[&](PassData& resources,
				renderer::RenderGraphBuilder& builder)
			{
				resources.from = render
					.get<RenderGraphIntermediateTarget>(entity).read(builder);

				resources.to = builder.write(
					render.get<RenderGraphFinalTarget>(entity).resource
					);
			},
			[&, entity](const PassData& resources,
				renderer::RenderGraphContext& ctx)
			{
				auto pass = ctx.beginRenderPass({ resources.to });

				variant::set(pass,
					variant(render.get<FinalTarget>(entity).format), render);

				bind::group<BlitInput>(pass, 0, render,
					ctx.resources().data<renderer::RenderGraphTexture>(
						resources.from).view);

				pass.Draw(3);

				pass.End();
			});
	}
}

} // anonymous namespace

void RenderGraphTargetsPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderGraphPlugin>() &&
		"RenderGraphTargetsPlugin requires RenderGraphPlugin");
}

void RenderGraphTargetsPlugin::build(Engine& engine)
{
	// Registered only for the layout.
	engine.addPlugin(BindGroupPlugin<BlitInput>{});

	engine.addSystem<Render, PreDraw, &create_targets>();
}

void RenderGraphTargetsPlugin::finish(Engine& engine)
{
	// This is a trick. Registered in finish so the resolve pass
	// is added after every other pass.
	engine.addSystem<Render, Draw, &add_blit_pass>();
}

} // namespace engine