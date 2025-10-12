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
#include "core/Console.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/ThreadPool.hpp"
#include "core/Utils.hpp"
#include "core/Units.hpp"
#include "core/TaskScheduler.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Vram.hpp"
#include "renderer/VramPrint.hpp"
#include "renderer/SwapchainTarget.hpp"
#include "renderer/Renderer.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPass.hpp"
#include "renderer/RenderPassBuilder.hpp"

#include "app/Settings.hpp"
#include "app/scene/SceneLoader.hpp"
#include "app/scene/Systems.hpp"
#include "app/renderer/Render.hpp"

#include <webgpu/webgpu_cpp.h>

namespace app
{
	App::App(Settings settings)
		: settings_(settings)
	{
		init();
	}

	void App::run()
	{
		core::Console console{};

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
		
		// Create high-level VRAM manager with small heap for testing
		renderer::Vram vram{ allocator, 1024 * 1024, 10 * 1024 * 1024 }; // 1 MB pages, 10 MB total

		Scene scene = SceneLoader::load(core::asset("scene.json"));

		sceneImportSystem(world, scene, rrc);
		configureSystem(world, settings_);

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			window.pollEvents();

			taskScheduler.pollTasks();

			renderer::FrameInput frameInput{};

			transformSystem(world, rrc, world.root());
			rtsCameraControllerSystem(world, inputState, dt);
			cameraUpdateSystem(world, rrc);

			buildFrameInput(world, rrc, allocator, vram, frameInput);

			renderer.render(renderGraph, frameInput, swapchainTarget);

			std::string title = std::format("{} ({:.2f})", settings_.title, timer.fps(1.0f));
			window.title(title);

			inputState.reset();
			vram.tick();
		}   
	}

	void App::init()
	{
		std::cout << "App name: " << settings_.appName << std::endl;
		std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;	
	}
}