#pragma once

#include <cstdint>
#include <span>
#include <thread>
#include <vector>

#include "platform/Window.hpp"
#include "core/Timer.hpp"
#include "core/ThreadPool.hpp"
#include "renderer/WgpuInstance.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "ecs/World.hpp"

#include "engine/View.hpp"
#include "engine/RenderTarget.hpp"

namespace engine
{

class Renderer;

struct EngineConfig
{
	size_t threadCount = std::thread::hardware_concurrency();
};

// Engine owns core resources and provides frame lifecycle.
// Systems are free functions called by the app.
class Engine
{
public:
	Engine(platform::Window& window, const EngineConfig& config = {});
	~Engine();

	// Non-copyable.
	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;

	// Non-moveable.
	Engine(Engine&&) = delete;
	Engine& operator=(Engine&&) = delete;

	void pollEvents();

	float tick();

	bool isCloseRequested() const;

	RenderTarget acquireFrame();

	void renderFrame(Renderer& renderer, const RenderTarget& target, std::span<const View> views);

	void presentFrame();

	// Platform
	[[nodiscard]] platform::Window& window() noexcept { return *window_; }
	[[nodiscard]] const platform::Window& window() const noexcept { return *window_; }

	// Core
	[[nodiscard]] core::Timer& timer() noexcept { return timer_; }
	[[nodiscard]] core::ThreadPool& threadPool() noexcept { return threadPool_; }

	// Renderer
	[[nodiscard]] renderer::WgpuInstance& wgpuInstance() noexcept { return wgpuInstance_; }
	[[nodiscard]] renderer::Surface& surface() noexcept { return surface_; }
	[[nodiscard]] renderer::Device& device() noexcept { return device_; }

	// ECS
	[[nodiscard]] ecs::World& world() noexcept { return world_; }

private:
	platform::Window* window_; // non-owning, must outlive Engine

	core::Timer timer_;
	core::ThreadPool threadPool_;

	// Initialization order matters.
	renderer::WgpuInstance wgpuInstance_;
	renderer::Surface surface_;
	renderer::Device device_;

	ecs::World world_;
};

} // namespace engine
