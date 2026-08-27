#include "engine/CompositePlugin.hpp"

#include <array>
#include <optional>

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
#include "engine/InputPlugin.hpp"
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

void resolve_pixel_viewport(entt::registry& registry)
{
	for (auto [entity, camera, rendersTo, composite] :
		registry.view<Camera, Relation<RendersTo>, Composite>().each())
	{
		const auto* window = registry.try_get<Window>(rendersTo);

		// TODO: take into account minimized and overlapped windows.
		if (!window)
		{
			continue;
		}

		const std::uint32_t windowWidth = window->platform.width();
		const std::uint32_t windowHeight = window->platform.height();

		camera.pixelViewport = math::Rectangle<std::uint32_t>{
			.x = static_cast<std::uint32_t>(
				static_cast<float>(windowWidth) *
				composite.normalizedViewport.x),
			.y = static_cast<std::uint32_t>(
				static_cast<float>(windowHeight) *
				composite.normalizedViewport.y),
			.width = static_cast<std::uint32_t>(
				static_cast<float>(windowWidth) *
				composite.normalizedViewport.width),
			.height = static_cast<std::uint32_t>(
				static_cast<float>(windowHeight) *
				composite.normalizedViewport.height),
		};
	}
}

void resolve_focus(entt::registry& registry)
{
	const MouseMotion& mouseMotion = registry.ctx().get<MouseMotion>();

	for (auto [entity, camera, composite, rendersTo] :
		registry.view<Camera, Composite, Relation<RendersTo>>().each())
	{
		const auto* window = registry.try_get<Window>(rendersTo);

		const bool isFocused = window != nullptr && window->isFocused &&
			camera.pixelViewport.contains(mouseMotion.x, mouseMotion.y);

		if (isFocused)
		{
			registry.emplace_or_replace<IsInputFocused>(entity);
		}
		else
		{
			registry.remove<IsInputFocused>(entity);
		}
	}
}

void prepare_blit_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
	const wgpu::Sampler& sampler = registry.ctx().get<BlitSampler>().sampler;

	for (auto [entity, colorTarget] :
		registry.view<ViewColorTargets>().each())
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
		.uri = "engine://shaders/post_process/blit.wgsl" };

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

	for (auto [entity, view, blitBindGroup, composite, rendersTo] :
		registry.view<View, BlitBindGroup, Composite,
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

		passEncoder.SetViewport(view.pixelViewport.x, view.pixelViewport.y,
			view.pixelViewport.width, view.pixelViewport.height, 0.0f, 1.0f);

		passEncoder.SetPipeline(pipeline);

		passEncoder.SetBindGroup(0, blitBindGroup.bindGroup);

		passEncoder.Draw(3);

		passEncoder.End();
	}
}

} // anonymous namespace

void CompositePlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(CompositePlugin, SurfacePlugin);
	OP_REQUIRE_PLUGIN(CompositePlugin, CameraPlugin);
	OP_REQUIRE_PLUGIN(CompositePlugin, WindowPlugin);
}

void CompositePlugin::build(Engine& engine)
{
	shader_source::load(engine.registry<Main>(),
		"engine://shaders/post_process/blit.wgsl");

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

	OP_ADD_SYSTEM(Main, PreUpdate, resolve_pixel_viewport);

	if (engine.hasPlugin<InputPlugin>())
	{
		OP_ADD_SYSTEM(Main, PreUpdate, resolve_focus);
	}

	// Extract, so that draw_blit can query only
	// views with Composite component.
	OP_ADD_SYSTEM(Render, Extract, extract::copy<Composite>);

	OP_ADD_SYSTEM(Render, Prepare, prepare_blit_bind_groups);
}

void CompositePlugin::finish(Engine& engine)
{
	// NOTE: this is a "hack" to add blit post-process after
	// all the other draw systems, as it needs to run last.
	OP_ADD_SYSTEM(Render, Draw, draw_blit).in<CompositeSet>();
}

} // namespace engine