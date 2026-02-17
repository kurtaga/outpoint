#pragma once

#include "platform/Window.hpp"
#include "renderer/WgpuInstance.hpp"
#include "renderer/Device.hpp"
#include "renderer/Surface.hpp"
#include "engine/detail/RenderCaches.hpp"
#include "engine/Engine.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

struct RenderPlugin
{
	void build(Engine& engine)
	{
		auto& renderWorld = engine.renderWorld;

		// Create wgpu instance.
		auto& instance = renderWorld.ctx().emplace<renderer::WgpuInstance>();

		// Check if window exists (windowed mode) or not (headless mode).
		auto* window = engine.mainWorld.ctx().find<platform::Window>();

		if (window)
		{
			// Windowed mode, thus create surface.
			auto nativeWindowHandle = window->nativeHandle();
			renderer::WindowHandle windowHandle{
				.window = nativeWindowHandle.hwnd,
				.display = nativeWindowHandle.hinstance
			};

			auto& surface = renderWorld.ctx().emplace<renderer::Surface>(
				instance, windowHandle);

			// Create device compatible with surface.
			auto& device = renderWorld.ctx().emplace<renderer::Device>(
				instance, surface);

			// Configure surface.
			surface.configure(device, renderer::SurfaceConfig{
				.width = window->width(),
				.height = window->height()
			});

			// Handle resize, reconfigure surface.
			engine.dispatcher.sink<WindowResizeEvent>().connect<
				[](entt::registry& rw, const WindowResizeEvent& e)
				{
					auto& device = rw.ctx().get<renderer::Device>();
					auto& surface = rw.ctx().get<renderer::Surface>();

					surface.configure(device, renderer::SurfaceConfig{
						.width = e.width,
						.height = e.height
						});
					
				}
			>(renderWorld);
		}
		else 
		{
			// Headless mode, thus create device without surface.
			renderWorld.ctx().emplace<renderer::Device>(instance);
		}

		// Initialize caches.
		renderWorld.ctx().emplace<SamplerCache>();
		renderWorld.ctx().emplace<ShaderCache>();
		renderWorld.ctx().emplace<BindGroupLayoutCache>();
		renderWorld.ctx().emplace<PipelineLayoutCache>();
		renderWorld.ctx().emplace<ComputePipelineCache>();
		renderWorld.ctx().emplace<RenderPipelineCache>();
		renderWorld.ctx().emplace<TextureCache>();

		engine.addSystem<Stage::Prepare>([&]() {
			auto* surface = renderWorld.ctx().find<renderer::Surface>();
			if (surface)
			{
				renderWorld.ctx().emplace<renderer::SurfaceTarget>(surface->acquireTarget());
			}
			});
	}
};

} // namespace engine
