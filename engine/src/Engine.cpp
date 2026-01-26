#include "engine/Engine.hpp"

#include <iostream>

#include "engine/Renderer.hpp"
#include "engine/Queries.hpp"

namespace engine
{

Engine::Engine(platform::Window& window, const EngineConfig& config)
	: window_(&window)
	, timer_()
	, threadPool_(config.threadCount)
	, wgpuInstance_()
	, surface_(wgpuInstance_, renderer::WindowHandle{
		window.nativeHandle().hwnd,
		window.nativeHandle().hinstance
	})
	, device_(wgpuInstance_, surface_)
	, world_()
{
	std::cout << "Engine initialized" << std::endl;

	surface_.configure(device_, renderer::SurfaceConfig{
		.width = window_->width(),
		.height = window_->height(),
		.format = wgpu::TextureFormat::BGRA8Unorm,
		.presentMode = wgpu::PresentMode::Fifo
	});
}

Engine::~Engine()
{
	std::cout << "Engine shutdown" << std::endl;
}

void Engine::pollEvents()
{
	window_->beginFrame();
	window_->pollEvents();
}

float Engine::tick()
{
	return timer_.tick();
}

bool Engine::isCloseRequested() const
{
	return window_->shouldClose();
}

RenderTarget Engine::acquireFrame()
{
	return RenderTarget{
		.color = surface_.acquireTextureView(),
		.depth = std::nullopt,
		.width = window_->width(),
		.height = window_->height()
	};
}

void Engine::renderFrame(Renderer& renderer, const RenderTarget& target, std::span<const View> views)
{
	for (size_t i = 0; i < views.size(); i++)
	{
		const View& view = views[i];
		DrawList draws = query::draw_list(world_, view);

		bool clear = (i == 0);
		renderer.render(view, draws, target, clear);
	}
}

void Engine::presentFrame()
{
	surface_.present();
}

} // namespace engine
