#include "engine/CompositePlugin.hpp"

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "core/Assets.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "graphics/BindGroup.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"

namespace engine
{

namespace // anonymous
{

struct BlitSampler
{
	graphics::Resource<wgpu::Sampler> sampler;
};

const graphics::BindGroupLayoutDescriptor COMPOSITE_VIEW_BLIT_LAYOUT = {
	.label = "composite_view_blit",
	.entries =
		{
			graphics::layout_entry::texture(
				0, wgpu::ShaderStage::Fragment, wgpu::TextureSampleType::Float),
			graphics::layout_entry::sampler(1, wgpu::ShaderStage::Fragment,
				wgpu::SamplerBindingType::Filtering),
		},
};

struct CompositeViewBindGroups
{
	graphics::BindGroup blit;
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
			.x = static_cast<std::uint32_t>(static_cast<float>(windowWidth) *
				composite.normalizedViewport.x),
			.y = static_cast<std::uint32_t>(static_cast<float>(windowHeight) *
				composite.normalizedViewport.y),
			.width =
				static_cast<std::uint32_t>(static_cast<float>(windowWidth) *
					composite.normalizedViewport.width),
			.height =
				static_cast<std::uint32_t>(static_cast<float>(windowHeight) *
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
	const graphics::Resource<wgpu::Sampler>& sampler =
		registry.ctx().get<BlitSampler>().sampler;

	for (auto [entity, colorTarget] : registry.view<ViewColorTargets>().each())
	{
		auto& viewBindGroups =
			registry.get_or_emplace<CompositeViewBindGroups>(entity);
		viewBindGroups.blit.build(device, pipelineCache,
			COMPOSITE_VIEW_BLIT_LAYOUT,
			{
				{0, colorTarget.current().view},
				{1, sampler},
			});
	}
}

graphics::RenderPipelineKeyDescriptor specialize_blit_pipeline(
	entt::registry& registry, wgpu::TextureFormat colorFormat)
{
	const graphics::ShaderModuleKey shader{
		.uri = "engine://shaders/post_process/blit.wgsl",
	};

	return graphics::RenderPipelineKeyDescriptor{
		.label = "blit",
		.layout = {COMPOSITE_VIEW_BLIT_LAYOUT},
		.vertex =
			{
				.shader = shader,
				.entryPoint = "vertex",
			},
		.fragment =
			graphics::FragmentState{
				.shader = shader,
				.entryPoint = "fragment",
				.colorTargets =
					{
						graphics::ColorTargetState{.format = colorFormat},
					},
			},
	};
}

void draw_blit(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	// Clear each surface once.
	for (auto [windowEntity, surfaceTarget, extractedWindow] :
		registry.view<SurfaceTarget, ExtractedWindow>().each())
	{
		const math::Color& clearColor = extractedWindow.clearColor;

		graphics::RenderPass pass = encoder.beginRenderPass({
			.label = "clear_surface",
			.colorAttachments =
				{
					wgpu::RenderPassColorAttachment{
						.view = surfaceTarget.view,
						.loadOp = wgpu::LoadOp::Clear,
						.storeOp = wgpu::StoreOp::Store,
						.clearValue =
							{
								clearColor.r,
								clearColor.g,
								clearColor.b,
								clearColor.a,
							},
					},
				},
		});

		pass.encoder.End();
	}

	for (auto [entity, view, viewBindGroups, composite, rendersTo] : registry
			 .view<View, CompositeViewBindGroups, Composite,
				 Relation<RendersTo>>()
			 .each())
	{
		const auto* surfaceTarget = registry.try_get<SurfaceTarget>(rendersTo);
		if (!surfaceTarget)
		{
			continue;
		}

		graphics::RenderPass pass = encoder.beginRenderPass({
			.label = "blit",
			.colorAttachments =
				{
					wgpu::RenderPassColorAttachment{
						.view = surfaceTarget->view,
						.loadOp = wgpu::LoadOp::Load,
						.storeOp = wgpu::StoreOp::Store,
					},
				},
		});

		const wgpu::RenderPipeline pipeline =
			*pipelineCache.load(specialize_blit_pipeline(
				registry, surfaceTarget->texture.GetFormat()));

		pass.encoder.SetViewport(view.pixelViewport.x, view.pixelViewport.y,
			view.pixelViewport.width, view.pixelViewport.height, 0.0f, 1.0f);

		pass.encoder.SetPipeline(pipeline);

		pass.encoder.SetBindGroup(0, viewBindGroups.blit);

		pass.encoder.Draw(3);

		pass.encoder.End();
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
	shader_source::load(
		engine.registry<Main>(), "engine://shaders/post_process/blit.wgsl");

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
