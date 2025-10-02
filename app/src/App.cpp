#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 
#include <cassert>

#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "ecs/Scene.hpp"
#include "rrc/Registry.hpp"
#include "core/ThreadPool.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/Utils.hpp"
#include "core/TaskScheduler.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/SwapchainTarget.hpp"
#include "renderer/Renderer.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPass.hpp"
#include "renderer/RenderPassBuilder.hpp"

#include "app/Settings.hpp"
#include "app/scene/World.hpp"
#include "app/render/Render.hpp"

namespace app
{
	App::App(Settings settings)
		: settings_(settings)
	{
		init();
	}

	void App::run()
	{
		core::Timer timer{};

		core::InputState inputState{};

		core::TaskScheduler taskScheduler{ settings_.threadCount };

		platform::Window window = platform::Window({
			.width = settings_.width,
			.height = settings_.height,
			.title = settings_.title
			});

		window.bind(&inputState);
		window.init();

		renderer::WgpuContext wgpu{};

		renderer::Surface surface{ wgpu.instance(), window.hwnd(), window.hinstance() };

		renderer::Device device{ wgpu, &surface };

		renderer::Allocator allocator{ wgpu, device };

		renderer::SwapchainTarget swapchainTarget{ surface };
		swapchainTarget.configure(device, allocator, settings_.width, settings_.height);

		renderer::Renderer renderer{ device, allocator };

		renderer::RenderGraph renderGraph = createRenderGraph();

		rrc::Registry rrc{};

		ecs::Scene scene{};

		app::World world{ scene, rrc };

		world.spawn()
			.at({ -10, 37, 0 }, { 0, 1, 0, 0 }, { 1, 1, 1 })
			.asGaussianSplat(core::asset("splats/katarina2.ply")).build();

		/*world.spawn()
			.at({ 25, 35, 15 }, { 0, 1, 0, 0 }, { 2, 2, 2 })
			.asGaussianSplat(core::asset("splats/Cabin_clear.splat")).build();

		world.spawn()
			.at({ 30, 0, 10 }, { 0.707, -0.707, 0, 0 }, { 0.15, 0.15, 0.15 })
			.asPointCloud(core::asset("pointclouds/GKOT_462_102.laz")).build();

		world.spawn()
			.at({ 0, 22, 0 }, { 0.707, -0.707, 0, 0 }, { 0.5, 0.5, 0.5 })
			.asPointCloud(core::asset("pointclouds/ljubljana.las")).build();*/

		world.spawn()
			.at({ -20, 35, 0 })
			.asCamera(settings_.width, settings_.height, settings_.fov,
				settings_.near, settings_.far).build();


		while (!window.shouldClose())
		{
			float dt = timer.tick();

			window.pollEvents();

			taskScheduler.pollTasks();

			renderer::FrameInput frameInput{};

			world.update(dt, inputState, taskScheduler, device, allocator, frameInput);

			renderer.render(renderGraph, frameInput, swapchainTarget);

			std::string title = std::format("{} ({:.2f})", settings_.title, timer.fps(1.0f));
			window.title(title);
		}
	}

	void App::init()
	{
		std::cout << "App name: " << settings_.appName << std::endl;
		std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
	}
}