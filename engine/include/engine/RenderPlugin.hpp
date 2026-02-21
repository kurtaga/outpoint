#pragma once

#include <cassert>

#include "engine/Engine.hpp"

#include "renderer/WgpuInstance.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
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

struct RenderSurface
{
    static constexpr bool in_place_delete = true;

	renderer::Surface instance;
};

namespace // anonymous
{

void clear_temporaries(World& render)
{
	const auto& view = render.registry().view<Temporary>();

	render.registry().destroy(view.begin(), view.end());
}

void extract_windows(World& main, World& render)
{
	const auto& view = main.registry().view<engine::Window>();
	for (auto [entity, window] : view.each())
	{
		bool isPrimary = main.registry().all_of<PrimaryWindow>(entity);

        auto* renderEntity = main.registry().try_get<RenderEntity>(entity);
        if (!renderEntity)
        {
            continue;
        }

		platform::NativeWindowHandle nativeHandle =
            window.instance.nativeHandle();

		render.registry().emplace_or_replace<ExtractedWindow>(
            renderEntity->target, ExtractedWindow{
#ifdef _WIN32
			.agnosticHandle = renderer::SurfaceWindowHandle{
				.window = nativeHandle.hwnd,
				.display = nativeHandle.hinstance
			},
#else	
			// TODO: support all platforms.
#endif
			.width = window.instance.width(),
			.height = window.instance.height(),
			.isPrimary = isPrimary
		});
	}
}

void prepare_surfaces(World& render)
{
    auto& wgpu = render.registry().ctx().get<renderer::WgpuInstance>();

    auto view = render.registry().view<ExtractedWindow>(entt::exclude<RenderSurface>);

    // Create surfaces for new windows.
    for (auto [entity, exWindow] : view.each())
    {
        render.registry().emplace<RenderSurface>(entity,
            RenderSurface{
                .instance = renderer::Surface{ wgpu, exWindow.agnosticHandle }
            });

        if (!render.registry().ctx().find<renderer::Device>() &&
            exWindow.isPrimary)
        {
            auto& renderSurface = 
                render.registry().get<RenderSurface>(entity);

            render.registry().ctx().emplace<renderer::Device>(
                wgpu, renderSurface.instance, renderer::DeviceDesc{});
        }
    }

    // Configure and resize.
    auto* device = render.registry().ctx().find<renderer::Device>();
    if (device)
    {
        for (auto [entity, exWindow, surface] :
            render.registry().view<ExtractedWindow, RenderSurface>().each())
        {
            if (!surface.instance.isConfigured())
            {
                surface.instance.configure(*device, renderer::SurfaceConfig{
                    .width = exWindow.width, .height = exWindow.height });
            }
            else if (surface.instance.width() != exWindow.width ||
                surface.instance.height() != exWindow.height)
            {
                surface.instance.resize(*device, exWindow.width,
                    exWindow.height);
            }
        }
    }
}

} // anonymous namespace

struct RenderPlugin
{
    void require(Engine& engine)
    {
        assert(engine.hasPlugin<SyncPlugin>() &&
            "RenderPlugin requires SyncPlugin");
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

		engine.scheduler().addSystem<Stage::Extract>([&engine]()
			{
				clear_temporaries(engine.render());

				extract_windows(engine.main(), engine.render());
			});

		engine.scheduler().addSystem<Stage::Prepare>([&engine]()
			{
				prepare_surfaces(engine.render());
			});
        
	}
};

} // namespace engine