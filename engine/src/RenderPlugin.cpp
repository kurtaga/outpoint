#include "engine/RenderPlugin.hpp"

#include "core/Assert.hpp"
#include "renderer/WgpuInstance.hpp"
#include "renderer/Device.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

namespace // anonymous
{

renderer::SurfaceWindowHandle native_to_agnostic_handle(
	platform::NativeWindowHandle native)
{
	return renderer::SurfaceWindowHandle{
#ifdef _WIN32
		.window = native.hwnd,
		.display = native.hinstance
#elif defined(__linux__)
		.window = reinterpret_cast<void*>(native.window),
		.display = native.display
#else
		// TODO: macOS support.
#endif
	};
}

void sync_windows(entt::registry& registry, entt::entity entity)
{
	registry.emplace<SyncTo<Render>>(entity);
}

void clear_temporaries(entt::registry& render)
{
	const auto& view = render.view<Temporary>();

	render.destroy(view.begin(), view.end());
}

void extract_windows(entt::registry& render, entt::registry*& main)
{
	const auto& view = main->view<Window>();
	for (auto [mainEntity, window] : view.each())
	{
		bool isPrimary = main->all_of<PrimaryWindow>(mainEntity);

		auto* synced =
			main->try_get<SyncedTo<Render>>(mainEntity);
		if (!synced)
		{
			continue;
		}

		platform::NativeWindowHandle nativeHandle =
			window.instance.nativeHandle();

		render.emplace_or_replace<ExtractedWindow>(
			synced->entity, ExtractedWindow{
			.agnosticHandle = native_to_agnostic_handle(nativeHandle),
			.width = window.instance.width(),
			.height = window.instance.height(),
			.isPrimary = isPrimary
		});
	}
}

void prepare_surfaces(entt::registry& render)
{
	auto& wgpu = render.ctx().get<renderer::WgpuInstance>();
	auto* device = render.ctx().find<renderer::Device>();

	if (!device)
	{
		return;
	}

	const auto& view = render.view<ExtractedWindow>();
	for (auto [entity, exWindow] : view.each())
	{
		auto* windowSurface =
			render.try_get<WindowSurface>(entity);

		if (!windowSurface)
		{
			renderer::Surface surface{ wgpu, exWindow.agnosticHandle };

			surface.configure(*device, renderer::SurfaceConfig{
				.width = exWindow.width, .height = exWindow.height });

			windowSurface = &render.emplace<WindowSurface>(entity,
				WindowSurface{ .surface = std::move(surface) });
		}
		else if (windowSurface->surface.width() != exWindow.width ||
			windowSurface->surface.height() != exWindow.height)
		{
			windowSurface->surface
				.resize(*device, exWindow.width, exWindow.height);
		}

		// Color target (acquired from surface each frame).
		auto target = windowSurface->surface.acquireTarget();
		render.emplace_or_replace<ColorTarget>(entity,
			ColorTarget{
				.view = target.view,
				.format = target.format,
				.width = target.width,
				.height = target.height
			});

		// Depth target (created once, recreated on resize).
		auto* depthTarget = render.try_get<DepthTarget>(entity);
		if (!depthTarget ||  depthTarget->texture.width() != target.width ||
			depthTarget->texture.height() != target.height)
		{
			render.emplace_or_replace<DepthTarget>(entity,
				DepthTarget{ 
					.texture = device->createTexture(
						renderer::TextureDesc{
							.width = target.width,
							.height = target.height,
							.format = wgpu::TextureFormat::Depth24Plus,
							.usage = renderer::TextureUsage::DepthStencil,
							.label = "depth_texture"
						})
					});
		}
	}
}

void present_surfaces(entt::registry& render)
{
	const auto& view = render.view<WindowSurface, ColorTarget>();

	for (auto [entity, windowSurface, renderTarget] : view.each())
	{
		windowSurface.surface.present();
	}

	render.clear<ColorTarget>();
}

} // anonymous namespace

void RenderPlugin::build(Engine& engine)
{
	// Create render world with stages.
	engine.addWorld<Render>();

	engine.addSchedule<Render, PreStartup>();
	engine.addSchedule<Render, Startup>();
	engine.addSchedule<Render, PostStartup>();
	engine.addSchedule<Render, Prepare>();
	engine.addSchedule<Render, Queue>();
	engine.addSchedule<Render, PreDraw>();
	engine.addSchedule<Render, Draw>();
	engine.addSchedule<Render, PostDraw>();
	engine.addSchedule<Render, Present>();

	engine.startupOrder<Render, PreStartup, Startup, PostStartup>();
	engine.order<Render, Prepare, Queue, PreDraw, Draw, PostDraw, Present>();

	// Add extract infrastructure.
	engine.addPlugin(ExtractPlugin<Render, Extract>{});

	auto& mainRegistry = engine.registry<Main>();
	auto& renderRegistry = engine.registry<Render>();

	renderRegistry.ctx().emplace<renderer::WgpuInstance>();

	renderRegistry.ctx().emplace<SamplerCache>();
	renderRegistry.ctx().emplace<ShaderCache>();
	renderRegistry.ctx().emplace<BindGroupLayoutCache>();
	renderRegistry.ctx().emplace<PipelineLayoutCache>();
	renderRegistry.ctx().emplace<RenderPipelineCache>();
	renderRegistry.ctx().emplace<ComputePipelineCache>();
	renderRegistry.ctx().emplace<TextureCache>();

	engine.addSystem<Render, Extract, &clear_temporaries>();

	if (engine.hasPlugin<WindowPlugin>())
	{
		OP_LOG_INFO("RenderPlugin in windowed mode");

		// Sync windows to render world on creation.
		mainRegistry.on_construct<Window>()
			.connect<&sync_windows>();

		// Window systems.
		engine.addSystem<Render, Extract, &extract_windows>();
		engine.addSystem<Render, Prepare, &prepare_surfaces>();
		engine.addSystem<Render, Present, &present_surfaces>();
	}
	else
	{
		OP_LOG_INFO("RenderPlugin in headless mode");
	}
}

void RenderPlugin::finish(Engine& engine)
{
	auto& mainRegistry = engine.registry<Main>();
	auto& renderRegistry = engine.registry<Render>();

	auto& wgpu = renderRegistry.ctx().get<renderer::WgpuInstance>();

	if (engine.hasPlugin<WindowPlugin>())
	{
		const auto& primaryWindow =
			mainRegistry.view<PrimaryWindow, Window>().front();

		auto& window = mainRegistry.get<Window>(primaryWindow);

		renderer::Surface surface{ wgpu, native_to_agnostic_handle(
				window.instance.nativeHandle()) };

		renderRegistry.ctx().emplace<renderer::Device>(wgpu, surface,
			renderer::DeviceDesc{});
	}
	else
	{
		renderRegistry.ctx()
			.emplace<renderer::Device>(wgpu,renderer::DeviceDesc{});
	}
}


} // namespace engine
