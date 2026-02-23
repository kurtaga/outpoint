#pragma once

#include "core/Assert.hpp"
#include "renderer/WgpuInstance.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "engine/Engine.hpp"
#include "engine/RenderCaches.hpp"
#include "engine/SyncPlugin.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

// Tag component, used in extract's clear() to 
// remove all entities that have this component.
struct Temporary
{
};

struct ExtractedWindow
{
	// Platform agnostic window handle.
	renderer::SurfaceWindowHandle agnosticHandle;

	uint32_t width = 0;
	uint32_t height = 0;

	bool isPrimary = false;
};

struct WindowSurface
{
    static constexpr bool in_place_delete = true;

	renderer::Surface surface;
};

struct RenderTarget
{
	wgpu::TextureView colorView;
	wgpu::TextureFormat colorFormat;
	uint32_t width;
	uint32_t height;
};

namespace // anonymous
{

renderer::SurfaceWindowHandle native_to_agnostic_handle(
	platform::NativeWindowHandle native)
{
	return renderer::SurfaceWindowHandle{
#ifdef _WIN32
		.window = native.hwnd,
		.display = native.hinstance
#else	
		// TODO: support all platforms.
#endif
	};
}

void create_device(World& main, World& render)
{
	auto& wgpu = render.registry().ctx().get<renderer::WgpuInstance>();

	// Get primary window handle to create a compatible device.
	auto view = main.registry().view<PrimaryWindow, Window>();

	OP_CHECK(view.size_hint() > 0 &&
		"No primary window found.");

	auto& primaryWindow = main.registry().get<Window>(view.front());

	platform::NativeWindowHandle nativeHandle =
		primaryWindow.instance.nativeHandle();

	// Temporary surface only for adapter selection.
	renderer::Surface throwawaySurface{ wgpu,
		native_to_agnostic_handle(nativeHandle) };

	render.registry().ctx().emplace<renderer::Device>(
		wgpu, throwawaySurface, renderer::DeviceDesc{});
}

void clear_temporaries(World& render)
{
	const auto& view = render.registry().view<Temporary>();

	render.registry().destroy(view.begin(), view.end());
}

void extract_windows(World& main, World& render)
{
	const auto& view = main.registry().view<engine::Window>();
	for (auto [mainEntity, window] : view.each())
	{
		bool isPrimary = main.registry().all_of<PrimaryWindow>(mainEntity);

        auto* syncedRender =
			main.registry().try_get<Relation<SyncedRender>>(mainEntity);
        if (!syncedRender)
        {
            continue; // not synced
        }

		platform::NativeWindowHandle nativeHandle =
            window.instance.nativeHandle();

		render.registry().emplace_or_replace<ExtractedWindow>(
            syncedRender->target, ExtractedWindow{
			.agnosticHandle = native_to_agnostic_handle(nativeHandle),
			.width = window.instance.width(),
			.height = window.instance.height(),
			.isPrimary = isPrimary
		});
	}
}

void prepare_surfaces(World& render)
{
	auto& wgpu = render.registry().ctx().get<renderer::WgpuInstance>();
	auto* device = render.registry().ctx().find<renderer::Device>();

	if (!device)
	{
		return;
	}

	const auto& view = render.registry().view<ExtractedWindow>();
	for (auto [entity, exWindow] : view.each())
	{
		auto* windowSurface =
			render.registry().try_get<WindowSurface>(entity);

		if (!windowSurface)
		{
			// First time (create, configure, emplace).
			renderer::Surface surface{ wgpu, exWindow.agnosticHandle };

			surface.configure(*device, renderer::SurfaceConfig{
				.width = exWindow.width, .height = exWindow.height });

			windowSurface = &render.registry().emplace<WindowSurface>(entity,
				WindowSurface{ .surface = std::move(surface) });
		}
		else if (windowSurface->surface.width() != exWindow.width ||
			windowSurface->surface.height() != exWindow.height)
		{
			// Resize.
			windowSurface->surface
				.resize(*device, exWindow.width, exWindow.height);
		}

		auto target = windowSurface->surface.acquireTarget();
		render.registry().emplace_or_replace<RenderTarget>(entity,
			RenderTarget{
				.colorView = target.view,
				.colorFormat = target.format,
				.width = target.width,
				.height = target.height
			});
	}
}

void present_surfaces(World& render)
{
	const auto& view = render.registry().view<WindowSurface, RenderTarget>();

	for (auto [entity, windowSurface, renderTarget] : view.each())
	{
		windowSurface.surface.present();
	}

	render.registry().clear<RenderTarget>();
}

} // anonymous namespace

struct RenderPlugin
{
    void require(Engine& engine)
    {
        OP_CHECK(engine.hasPlugin<SyncPlugin>() &&
            "RenderPlugin requires SyncPlugin");

        OP_CHECK(engine.hasPlugin<WindowPlugin>() &&
            "RenderPlugin requires WindowPlugin");
    }

	void build(Engine& engine)
	{
		auto& renderContext = engine.render().registry().ctx();

		renderContext.emplace<renderer::WgpuInstance>();

		renderContext.emplace<SamplerCache>();
		renderContext.emplace<ShaderCache>();
		renderContext.emplace<BindGroupLayoutCache>();
		renderContext.emplace<PipelineLayoutCache>();
		renderContext.emplace<RenderPipelineCache>();
		renderContext.emplace<ComputePipelineCache>();
		renderContext.emplace<TextureCache>();

		engine.scheduler().addSystem<Stage::Startup>([&engine]()
			{
				create_device(engine.main(), engine.render());
			});

		engine.scheduler().addSystem<Stage::Extract>([&engine]()
			{
				clear_temporaries(engine.render());

				extract_windows(engine.main(), engine.render());
			});

		engine.scheduler().addSystem<Stage::Prepare>([&engine]()
			{
				prepare_surfaces(engine.render());
			});

		engine.scheduler().addSystem<Stage::Present>([&engine]()
			{
				present_surfaces(engine.render());
			});
	}
};

} // namespace engine