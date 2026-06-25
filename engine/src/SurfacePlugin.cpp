#include "engine/SurfacePlugin.hpp"

#include "graphics/WgpuInstance.hpp"
#include "graphics/Device.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

namespace // anonymous
{

graphics::SurfaceWindowHandle native_to_agnostic_handle(
	platform::NativeWindowHandle native)
{
	return graphics::SurfaceWindowHandle{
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

// Sync window entities from main into the render world.
void sync_window_entity(entt::registry& registry, entt::entity entity)
{
	registry.emplace<SyncToRender>(entity);
}

void extract_windows(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainEntity, window, renderEntity] :
		mainRegistry.view<Window, RenderEntity>().each())
	{
		const bool isPrimary = mainRegistry.all_of<PrimaryWindow>(mainEntity);

		const platform::NativeWindowHandle nativeHandle =
			window.instance.nativeHandle();

		renderRegistry.emplace_or_replace<ExtractedWindow>(
			renderEntity, ExtractedWindow{
				.agnosticHandle = native_to_agnostic_handle(nativeHandle),
				.width = window.instance.width(),
				.height = window.instance.height(),
				.isPrimary = isPrimary
			});
	}
}

void prepare_surfaces(entt::registry& renderRegistry)
{
	auto& wgpuInstance = renderRegistry.ctx().get<graphics::WgpuInstance>();
	auto& device = renderRegistry.ctx().get<graphics::Device>();

	for (auto [entity, exWindow] : renderRegistry.view<ExtractedWindow>().each())
	{
		auto* windowSurface = renderRegistry.try_get<WindowSurface>(entity);

		if (!windowSurface)
		{
			windowSurface = &renderRegistry.emplace<WindowSurface>(entity,
				WindowSurface{
					.surface =
						wgpuInstance.createSurface(exWindow.agnosticHandle)
				});
		}

		bool isReconfigured =
			windowSurface->surface.configure(device, graphics::SurfaceConfig{
				.width = exWindow.width,
				.height = exWindow.height
				});

		wgpu::Texture surfaceTexture =
			windowSurface->surface.currentTexture(); // swapchain texture

		renderRegistry.emplace_or_replace<SwapchainTarget>(entity,
			SwapchainTarget{
				.texture = surfaceTexture,
				.view = surfaceTexture.CreateView(),
			});

		auto* depth = renderRegistry.try_get<DepthTarget>(entity);
		if (!depth || isReconfigured)
		{
			wgpu::Texture depthTexture = device.createTexture(
				wgpu::TextureDescriptor{
					.usage = wgpu::TextureUsage::RenderAttachment,
					.size = { exWindow.width, exWindow.height },
					.format = DEPTH_FORMAT,
				});

			renderRegistry.emplace_or_replace<DepthTarget>(entity,
				DepthTarget{
					.texture = depthTexture,
					.view = depthTexture.CreateView()
				});
		}
	}
}

void present_surfaces(entt::registry& renderRegistry)
{
	for (auto [entity, windowSurface, target] :
		renderRegistry.view<WindowSurface, SwapchainTarget>().each())
	{
		windowSurface.surface.present();
	}

	renderRegistry.clear<SwapchainTarget>();
}

} // anonymous namespace

void SurfacePlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(SurfacePlugin, ExtractPlugin);
	OP_REQUIRE_PLUGIN(SurfacePlugin, WindowPlugin);
}

void SurfacePlugin::build(Engine& engine)
{
	engine.registry<Main>().on_construct<Window>()
		.connect<&sync_window_entity>();

	engine.addSystem<Render, Extract>(extract_windows);
	engine.addSystem<Render, Prepare>(prepare_surfaces);
	engine.addSystem<Render, PostDraw>(present_surfaces);
}

} // namespace engine
