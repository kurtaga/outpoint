#include "engine/SurfacePlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "graphics/Device.hpp"
#include "graphics/WgpuInstance.hpp"

namespace engine
{

namespace // anonymous
{

// Sync window entities from main into the render world.
void on_window_construct(entt::registry& registry, entt::entity entity)
{
	registry.emplace<SyncToRender>(entity);
}

graphics::SurfaceWindowHandle native_to_agnostic_handle(
	platform::NativeWindowHandle native)
{
	return graphics::SurfaceWindowHandle{
#ifdef _WIN32
		.window = native.hwnd, .display = native.hinstance
#elif defined(__linux__)
		.window = reinterpret_cast<void*>(native.window),
		.display = native.display
#elif defined(__EMSCRIPTEN__)
		.canvasSelector = native.canvasSelector,
#else
	// TODO: macOS support.
#endif // _WIN32
	};
}

void extract_windows(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainEntity, window, renderEntity] :
		mainRegistry.view<Window, RenderEntity>().each())
	{
		const bool isPrimary = mainRegistry.all_of<PrimaryWindow>(mainEntity);

		const platform::NativeWindowHandle nativeHandle =
			window.platform.nativeHandle();

		renderRegistry.emplace_or_replace<ExtractedWindow>(renderEntity,
			ExtractedWindow{
				.agnosticHandle = native_to_agnostic_handle(nativeHandle),
				.width = window.platform.width(),
				.height = window.platform.height(),
				.isPrimary = isPrimary,
				.isMinimized = window.platform.isMinimized(),
				.clearColor = window.clearColor,
			});
	}
}

void prepare_surfaces(entt::registry& registry)
{
	auto& wgpuInstance = registry.ctx().get<graphics::WgpuInstance>();
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, extractedWindow] :
		registry.view<ExtractedWindow>().each())
	{
		// Skip minimized and zero-sized windows.
		// The OS returns a swapchain texture for reuse only after
		// showing it on screen, and a minimized window is never shown.
		// That is why no texture ever frees up and
		// graphics::Surface::currentTexture blocks (~1s timeout, every frame).
		// Skipping adds no SurfaceTarget, so draw and present systems ignore
		// the window.
		// FIXME: (issue #6) detect also fully-occluded windows.
		if (extractedWindow.isMinimized || extractedWindow.width == 0 ||
			extractedWindow.height == 0)
		{
			continue;
		}

		auto* windowSurface = registry.try_get<WindowSurface>(entity);

		if (!windowSurface)
		{
			windowSurface = &registry.emplace<WindowSurface>(entity,
				WindowSurface{
					.surface = wgpuInstance.createSurface(
						extractedWindow.agnosticHandle),
				});
		}

		windowSurface->surface.configure(device,
			graphics::SurfaceConfig{
				.width = extractedWindow.width,
				.height = extractedWindow.height,
			});

		wgpu::Texture surfaceTexture =
			windowSurface->surface.currentTexture(); // get swapchain texture

		// Check surface texture status.
		if (!surfaceTexture)
		{
			// SurfaceTarget components are cleared in present_surfaces system.
			continue; // not successful status, skip
		}

		registry.emplace_or_replace<SurfaceTarget>(entity,
			SurfaceTarget{
				.texture = surfaceTexture,
				.view = surfaceTexture.CreateView(),
			});
	}
}

void present_surfaces(entt::registry& renderRegistry)
{
	for (auto [entity, windowSurface, target] :
		renderRegistry.view<WindowSurface, SurfaceTarget>().each())
	{
		windowSurface.surface.present();
	}

	renderRegistry.clear<SurfaceTarget>();
}

} // anonymous namespace

void SurfacePlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(SurfacePlugin, ExtractPlugin);
	OP_REQUIRE_PLUGIN(SurfacePlugin, WindowPlugin);
}

void SurfacePlugin::build(Engine& engine)
{
	// NOTE: manual binding instead of EnTT auto-binding
	// (a static on_construct method on component itself).
	// That is because attaching a surface is behavior SurfacePlugin
	// brings in, not intrinsic to WindowPlugin.
	engine.registry<Main>()
		.on_construct<Window>()
		.connect<&on_window_construct>();

	OP_ADD_SYSTEM(Render, Extract, extract_windows);
	OP_ADD_SYSTEM(Render, Prepare, prepare_surfaces);
	OP_ADD_SYSTEM(Render, PostDraw, present_surfaces).after<SubmitSet>();
}

} // namespace engine
