#include "engine/EdlPlugin.hpp"

#include <array>

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "renderer/SingleBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/PipelineVariant.hpp"
#include "engine/BindGroupPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/RenderGraphTargetsPlugin.hpp"
#include "engine/CameraPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct EdlUniform
{
	float strength = 1.0f;
	float radiusPixels = 1.0f;
	float _pad0[2] = { 0.0f };
};
static_assert(sizeof(EdlUniform) % 16 == 0);

struct EdlInput
{
	static constexpr std::array<wgpu::BindGroupLayoutEntry, 2> layoutEntries = {
		renderer::bgl::texture_2d(0, wgpu::ShaderStage::Fragment,
			wgpu::TextureSampleType::Depth),
		renderer::bgl::uniform(1, wgpu::ShaderStage::Fragment,
			sizeof(EdlUniform), /*hasDynamicOffset=*/false),
	};
};

} // namespace anonymous

namespace bind
{

template <>
struct Binder<EdlInput>
{
	static void set(wgpu::RenderPassEncoder& pass, uint32_t slot,
		entt::registry& render, const wgpu::TextureView& depth,
		const renderer::Buffer& uniform)
	{
		auto& device = render.ctx().get<renderer::Device>();
		auto& layouts = render.ctx().get<BindGroupLayoutCache>();

		const std::array entries = {
			renderer::bg::texture(0, depth),
			renderer::bg::buffer(1, uniform, 0, sizeof(EdlUniform)),
		};

		renderer::BindGroup group = device.createBindGroup(
			*layouts[type::id<EdlInput>()],
			renderer::BindGroupDesc{
				.entries = entries,
				.label = "edl_input" });

		pass.SetBindGroup(slot, group.handle(), 0, nullptr);
	}
};

} // namespace bind

namespace // anonymous
{

const RenderPipelineVariant EDL_VARIANT{
	.vertexShaderPath = "assets/shaders/post_process/edl.wgsl",
	.fragmentShaderPath = "assets/shaders/post_process/edl.wgsl",
	.colorTargetStates = {
		{
			.format = wgpu::TextureFormat::RGBA16Float,
			.blend = renderer::blend::multiply(),
		}
	},
	.bindGroupLayoutIds = {
		type::id<EdlInput>(),
		type::id<PerView>()
	},
	.label = "edl"
};

} // anonymous namespace

namespace // anonymous
{

void extract_edl_settings(entt::registry& render, entt::registry*& main)
{
	for (auto [entity, settings, synced] :
		main->view<Edl, SyncedTo<Render>>().each())
	{
		render.emplace_or_replace<Edl>(synced, settings);
	}
}

void prepare_edl(entt::registry& render)
{
	auto& device = render.ctx().get<renderer::Device>();

	for (auto [camera, settings] : render.view<Edl>().each())
	{
		if (!render.all_of<renderer::SingleBuffer<EdlUniform>>(camera))
		{
			render.emplace<renderer::SingleBuffer<EdlUniform>>(
				camera, device, renderer::BufferUsage::Uniform);
		}

		auto& buffer = render.get<renderer::SingleBuffer<EdlUniform>>(camera);
		buffer.set(EdlUniform{
			.strength = settings.strength,
			.radiusPixels = settings.radiusPixels });
		buffer.flush();
	}
}

void add_edl_pass(entt::registry& render)
{
	struct PassData
	{
		renderer::RenderGraphResource color;
		renderer::RenderGraphResource depth;
	};

	auto& graph = render.ctx().get<renderer::RenderGraph>();

	for (entt::entity camera :
		render.view<Edl, Relation<RendersTo>,
			renderer::SingleBuffer<EdlUniform>>())
	{
		entt::entity target = render.get<Relation<RendersTo>>(camera);

		if (!render.all_of<RenderGraphIntermediateTarget,
			RenderGraphDepthTarget>(target))
		{
			continue;
		}

		graph.addPass<PassData>("edl",
			[&](PassData& resources,
				renderer::RenderGraphBuilder& builder)
			{
				resources.depth = render
					.get<RenderGraphDepthTarget>(target).read(builder);

				// The multiply blend never samples the color.
				resources.color = render
					.get<RenderGraphIntermediateTarget>(target).write(builder);
			},
			[&, camera](const PassData& resources,
				renderer::RenderGraphContext& ctx)
			{
				auto pass = ctx.beginRenderPass({ resources.color });

				variant::set(pass, EDL_VARIANT, render);

				auto& buffer =
					render.get<renderer::SingleBuffer<EdlUniform>>(camera);

				bind::group<EdlInput>(pass, 0, render,
					ctx.resources().data<renderer::RenderGraphTexture>(
						resources.depth).view,
					buffer.buffer());

				bind::group<PerView>(pass, 1, render, camera);

				pass.Draw(3);

				pass.End();
			});
	}
}

} // anonymous namespace

void EdlPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<RenderGraphPlugin>() &&
		"EdlPlugin requires RenderGraphPlugin");

	OP_CHECK(engine.hasPlugin<CameraPlugin>() &&
		"EdlPlugin requires CameraPlugin");
}

void EdlPlugin::build(Engine& engine)
{
	engine.addPlugin(BindGroupPlugin<EdlInput>{});

	engine.addSystem<Render, Extract, &extract_edl_settings>();
	engine.addSystem<Render, Prepare, &prepare_edl>();
}

void EdlPlugin::finish(Engine& engine)
{
	engine.addSystem<Render, Draw, &add_edl_pass>();
}

} // namespace engine