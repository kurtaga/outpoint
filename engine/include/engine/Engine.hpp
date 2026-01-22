#pragma once

#include <cstdint>
#include <span>
#include <thread>
#include <vector>

#include "platform/Window.hpp"
#include "core/Timer.hpp"
#include "core/Rect.hpp"
#include "core/ThreadPool.hpp"

#include "renderer/WgpuInstance.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"

#include "ecs/World.hpp"
#include "ecs/Events.hpp"
#include "ecs/Schedule.hpp"

#include "engine/View.hpp"

namespace engine
{

class Renderer;
struct RenderTarget;

struct EngineConfig
{
	size_t threadCount = std::thread::hardware_concurrency();
};

// Engine glues together platform (window) and renderer (WebGPU).
// Owns the core systems and provides access to them.
class Engine
{
public:
	Engine(platform::Window& window, const EngineConfig& config = {});
	~Engine();

	// Non-copyable.
	Engine(const Engine& other) = delete;
	Engine& operator=(const Engine& other) = delete;

	// Non-moveable (pointers to members would be invalidated).
	Engine(Engine&& other) = delete;
	Engine& operator=(Engine&& other) = delete;

	// Runs ECS systems (input, gameplay).
	void update();

	// Renders the provided views to the surface.
	// Acquires swapchain texture, renders all views, and presents.
	void render(Renderer& renderer, std::span<const View> views);

	// Returns views for all active cameras.
	// Computes fresh each call. Use for tileset LOD, culling, etc.
	[[nodiscard]] std::vector<View> activeViews();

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
	[[nodiscard]] ecs::Events& events() noexcept { return events_; }
	[[nodiscard]] ecs::Schedule& schedule() noexcept { return schedule_; }

	// Accessors
	[[nodiscard]] bool isRunning() const noexcept { return !shutdown_; }

private:
	bool shutdown_ = false;
	float deltaTime_ = 0.0f;

	platform::Window* window_; // non-owning, must outlive Engine

	core::Timer timer_;
	core::ThreadPool threadPool_;

	// Initialization order matters.
	renderer::WgpuInstance wgpuInstance_;
	renderer::Surface surface_;
	renderer::Device device_;

	ecs::World world_;
	ecs::Events events_;
	ecs::Schedule schedule_;
};

} // namespace engine
