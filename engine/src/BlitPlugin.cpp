#include "engine/BlitPlugin.hpp"

#include <array>
#include <optional>
#include <unordered_set>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "core/Assets.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/WindowPlugin.hpp"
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

void compute_blit_viewport(entt::registry& registry)
{
	for (auto [entity, rendersTo, blitRegion] :
		registry.view<Relation<RendersTo>, BlitPresent>().each())
	{
		const auto* window = registry.try_get<Window>(rendersTo);

		// TODO: take into account minimized and overlapped windows.
		if (!window)
		{
			continue;
		}

		const uint32_t windowWidth = window->platform.width();
		const uint32_t windowHeight = window->platform.height();

		const Viewport viewport{
			.x = static_cast<uint32_t>(static_cast<float>(windowWidth) *
				blitRegion.normalizedViewport.x),
			.y = static_cast<uint32_t>(static_cast<float>(windowHeight) *
				blitRegion.normalizedViewport.y),
			.width = static_cast<uint32_t>(static_cast<float>(windowWidth) *
				blitRegion.normalizedViewport.width),
			.height = static_cast<uint32_t>(static_cast<float>(windowHeight) *
				blitRegion.normalizedViewport.height),
		};

		registry.emplace_or_replace<Viewport>(entity, viewport);
	}
}

void prepare_blit_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	const wgpu::Sampler& sampler = registry.ctx().get<BlitSampler>().sampler;

	// Only blit-presented cameras (those with a BlitPresent component) get a bind
	// group; other presenters (e.g. the UI panel) show the texture themselves.
	for (auto [entity, colorTarget, blit] :
		registry.view<ViewColorTargets, BlitPresent>().each())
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

void draw_blit(entt::registry& registry)
{
	auto& draw = registry.ctx().get<DrawContext>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	// Clear each surface once.
	for (auto [windowEntity, surfaceTarget, extractedWindow] :
		registry.view<SurfaceTarget, ExtractedWindow>().each())
	{
		const math::Color& clearColor = extractedWindow.clearColor;

		wgpu::RenderPassEncoder passEncoder = draw.beginProfiledRenderPass({
			.label = "clear_surface",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = surfaceTarget.view,
					.loadOp = wgpu::LoadOp::Clear,
					.storeOp = wgpu::StoreOp::Store,
					.clearValue = { clearColor.r, clearColor.g,
						clearColor.b, clearColor.a },
				},
			},
		});

		passEncoder.End();
	}

	for (auto [entity, viewport, blitBindGroup, rendersTo] :
		registry.view<Viewport, BlitBindGroup,
			Relation<RendersTo>>().each())
	{
		const auto* surfaceTarget = registry.try_get<SurfaceTarget>(rendersTo);
		if (!surfaceTarget)
		{
			continue;
		}

		wgpu::RenderPassEncoder passEncoder = draw.beginProfiledRenderPass({
			.label = "blit",
			.colorAttachments = {
				wgpu::RenderPassColorAttachment{
					.view = surfaceTarget->view,
					.loadOp = wgpu::LoadOp::Load,
					.storeOp = wgpu::StoreOp::Store,
				},
			},
		});

		const wgpu::RenderPipeline pipeline = *pipelineCache.load(
			specialize_blit_pipeline(registry,
				surfaceTarget->texture.GetFormat()));

		passEncoder.SetViewport(viewport.x, viewport.y,
			viewport.width, viewport.height, 0.0f, 1.0f);

		passEncoder.SetPipeline(pipeline);

		passEncoder.SetBindGroup(0, blitBindGroup.bindGroup);

		passEncoder.Draw(3);
		
		passEncoder.End();
	}
}

} // anonymous namespace

void BlitPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(BlitPlugin, SurfacePlugin);
	OP_REQUIRE_PLUGIN(BlitPlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(BlitPlugin, WindowPlugin);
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

	OP_ADD_SYSTEM(Main, PostUpdate, compute_blit_viewport);

	OP_ADD_SYSTEM(Render, Extract, extract::copy<BlitPresent>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_blit_bind_groups);
}

void BlitPlugin::finish(Engine& engine)
{
	// NOTE: this is a "hack" to add blit post-process after
	// all the other draw systems, as it needs to run last.
	OP_ADD_SYSTEM(Render, Draw, draw_blit);
}

} // namespace engine