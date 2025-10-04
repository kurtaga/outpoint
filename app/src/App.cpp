#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 
#include <cassert>

#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "ecs/World.hpp"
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
#include "app/scene/SceneLoader.hpp"
#include "app/scene/Systems.hpp"
#include "app/renderer/Render.hpp"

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

		ecs::World world{};

		Scene scene = SceneLoader::load(core::asset("cube_scene.json"));

		sceneImportSystem(world, scene, rrc);
		configureSystem(world, settings_);

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			window.pollEvents();

			taskScheduler.pollTasks();

			renderer::FrameInput frameInput{};

			transformSystem(world, rrc, world.root());
			bboxSystem(world, rrc);

	        flyCameraControllerSystem(world, rrc, inputState, dt);

			streamTargetSystem(world, rrc);
	        streamingSystem(world, rrc, allocator, taskScheduler);
	        cullingSystem(world, rrc);
	        frameUploadSystem(world, rrc, allocator, device);

	        frameInputSystem(world, rrc, frameInput);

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