#include "engine/BlitPlugin.hpp"

#include <array>
#include <optional>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
#include "engine/SurfacePlugin.hpp"
#include "core/Assets.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/Type.hpp"
#include "graphics/Device.hpp"
#include "graphics/GpuProfiler.hpp"
#include "graphics/PipelineCache.hpp"

namespace engine
{

namespace // anonymous
{

struct BlitSampler
{
	wgpu::Sampler sampler;
};

struct BlitBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<BlitBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Fragment,
				.texture = wgpu::TextureBindingLayout{
					.sampleType = wgpu::TextureSampleType::Float,
					.viewDimension = wgpu::TextureViewDimension::e2D,
				},
			},
			wgpu::BindGroupLayoutEntry{
				.binding = 1,
				.visibility = wgpu::ShaderStage::Fragment,
				.sampler = wgpu::SamplerBindingLayout{
					.type = wgpu::SamplerBindingType::Filtering,
				},
			},
		},
	};

	size_t currentCachedTextureId = 0;
	wgpu::BindGroup bindGroup;
};

graphics::RenderPipelineKeyDescriptor specialize_blit_pipeline(
	entt::registry& registry, wgpu::TextureFormat colorFormat)
{
	const graphics::ShaderModuleKey shader{
		.shader = registry.ctx().get<core::Assets<graphics::ShaderLoader>>()
			.loadPersistent("engine://shaders/post_process/blit.wgsl") };

	return graphics::RenderPipelineKeyDescriptor{
		.label = "blit",
		.layout = { BlitBindGroup::LAYOUT },
		.vertex = {
			.shader = shader,
			.entryPoint = "vertex",
		},
		.fragment = graphics::FragmentState{
			.shader = shader,
			.entryPoint = "fragment",
			.colorTargets = {
				graphics::ColorTargetState{ .format = colorFormat },
			},
		},
	};
}

void prepare_blit_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	const wgpu::Sampler& sampler = registry.ctx().get<BlitSampler>().sampler;

	for (auto [entity, colorTarget] : registry.view<ViewColorTargets>().each())
	{
		if (auto* existing = registry.try_get<BlitBindGroup>(entity);
			existing &&
			existing->currentCachedTextureId == colorTarget.current().id)
		{
			continue; // source unchanged, reuse bind group
		}

		registry.emplace_or_replace<BlitBindGroup>(entity,
			colorTarget.current().id,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<BlitBindGroup>(),
				.layout = *pipelineCache.load(BlitBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.textureView = colorTarget.current().view,
					},
					wgpu::BindGroupEntry{
						.binding = 1,
						.sampler = sampler,
					},
				},
			}));
	}
}

void post_process_blit(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	auto* profiler = registry.ctx().find<graphics::GpuProfiler>();

	for (auto [entity, view, blitBindGroup, windowEntity] :
		registry.view<View, BlitBindGroup, Relation<RendersTo>>().each())
	{
		// Skip minimized and zero-sized surfaces.
		const auto* surfaceTarget =
			registry.try_get<SurfaceTarget>(windowEntity);
		if (!surfaceTarget)
		{
			continue;
		}

		wgpu::RenderPassEncoder pass = encoder.beginRenderPass({
			.label = "blit",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = surfaceTarget->view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { 0.0, 0.0, 0.0, 1.0 }
				}
			},
			.timestampWrites = profiler ?
				profiler->trackPass("blit") :
				std::nullopt,
		});

		const wgpu::RenderPipeline pipeline = *pipelineCache.load(
			specialize_blit_pipeline(registry,
				surfaceTarget->texture.GetFormat()));

		pass.SetViewport(view.viewport.x, view.viewport.y,
			view.viewport.width, view.viewport.height, 0.0f, 1.0f);
		pass.SetPipeline(pipeline);
		pass.SetBindGroup(0, blitBindGroup.bindGroup);
		pass.Draw(3);
		pass.End();
	}
}

} // anonymous namespace

void BlitPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(BlitPlugin, SurfacePlugin);
	OP_REQUIRE_PLUGIN(BlitPlugin, ViewPlugin);
}

void BlitPlugin::build(Engine& engine)
{
	entt::registry& registry = engine.registry<Render>();
	auto& device = registry.ctx().get<graphics::Device>();

	registry.ctx().emplace<BlitSampler>(BlitSampler{
		.sampler = device.createSampler(wgpu::SamplerDescriptor{
			.addressModeU = wgpu::AddressMode::ClampToEdge,
			.addressModeV = wgpu::AddressMode::ClampToEdge,
			.magFilter = wgpu::FilterMode::Linear,
			.minFilter = wgpu::FilterMode::Linear,
		}),
	});

	engine.addSystem<Render, Prepare>(prepare_blit_bind_groups);
}

void BlitPlugin::finish(Engine& engine)
{
	// NOTE: this is a "hack" to add blit post-process after
	// all the other draw systems, as it needs to run last.
	engine.addSystem<Render, Draw>(post_process_blit)
		.label("post_process_blit");
}

} // namespace engine