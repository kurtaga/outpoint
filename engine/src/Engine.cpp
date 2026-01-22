#include "engine/Engine.hpp"

#include <iostream>
#include <cstring>
#include <span>

#include "platform/InputState.hpp"
#include "renderer/Device.hpp"
#include "renderer/BufferAllocator.hpp"
#include "engine/systems/OrbitCameraSystem.hpp"
#include "engine/Renderer.hpp"
#include "engine/RenderTarget.hpp"
#include "engine/Extract.hpp"

namespace engine
{

Engine::Engine(platform::Window& window, const EngineConfig& config)
	:
	// Platform
	window_(&window),
	// Core
	timer_(), threadPool_(config.threadCount)
	// Ecs
	, world_(), events_(), schedule_()
	// Renderer
	, wgpuInstance_(), surface_(wgpuInstance_, renderer::WindowHandle{
		window.nativeHandle().hwnd,
		window.nativeHandle().hinstance
	}), device_(wgpuInstance_, surface_)
{
	std::cout << "Engine initialized" << std::endl;

	surface_.configure(device_, renderer::SurfaceConfig{
		.width = window_->width(),
		.height = window_->height(),
		.format = wgpu::TextureFormat::BGRA8Unorm,
		.presentMode = wgpu::PresentMode::Fifo
	});

	// Add resources for systems.
	world_.emplaceResource<platform::InputState&>(window_->input());
	world_.emplaceResource<core::Timer&>(timer_);

	// Add systems.
	schedule_.addSystem<OrbitCameraSystem>(ecs::Stage::Input);
	// Note: ExtractFrameDrawSystem removed - extraction now happens in render()

	// Initialize scheduler (after adding all systems).
	schedule_.init(world_, events_);
}

Engine::~Engine()
{
	std::cout << "Engine shutdown" << std::endl;

	// Run shutdown systems.
	schedule_.shutdown(world_, events_);
}

void Engine::update()
{
	// Tick timer and get delta time.
	deltaTime_ = timer_.tick();

	// Begin frame - resets input deltas.
	window_->beginFrame();

	// Poll window/input events.
	window_->pollEvents();

	// Run ECS systems.
	schedule_.run(world_, events_);

	// Dispatch queued events.
	events_.flushAll();
}

std::vector<View> Engine::activeViews()
{
	std::vector<View> views;
	
	std::vector<ecs::Entity> cameras = extract::activeCameras(world_);

	views.reserve(cameras.size());
	for (ecs::Entity camera : cameras)
	{
		views.push_back(extract::view(world_, camera));
	}

	return views;
}

void Engine::render(Renderer& renderer, std::span<const View> views)
{
	// Acquire swapchain texture for this frame.
	RenderTarget target{
		.color = surface_.acquireTextureView(),
		.depth = std::nullopt,
		.width = window_->width(),
		.height = window_->height()
	};

	// Render each view.
	for (size_t i = 0; i < views.size(); i++)
	{
		const View& view = views[i];
		DrawList draws = extract::drawList(world_, view);

		bool clear = (i == 0);
		renderer.render(view, draws, target, clear);
	}

	// Present.
	surface_.present();
}

} // namespace engine
