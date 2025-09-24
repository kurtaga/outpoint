#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 
#include <cassert>

#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "rrc/Registry.hpp"
#include "ecs/Scene.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/Utils.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/SwapchainTarget.hpp"
#include "renderer/FrameInput.hpp"
#include "renderer/Renderer.hpp"

#include "app/Settings.hpp"
#include "app/scene/SceneSystems.hpp"
#include "app/scene/InputSystems.hpp"
#include "app/scene/RenderSystems.hpp"
#include "app/scene/EntityFactories.hpp"
#include "app/render/RenderGraph.hpp"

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

		platform::Window window = platform::Window({
			.width = settings_.width,
			.height = settings_.height,
			.title = settings_.title
			});

		window.bind(&inputState);
		window.init();

		renderer::WgpuContext wgpu{};

		renderer::Surface surface(wgpu.instance(), window.hwnd(), window.hinstance());

		renderer::Device device{ wgpu, &surface };

		renderer::Allocator allocator{ wgpu, device };

		renderer::SwapchainTarget swapchainTarget{ surface };
		swapchainTarget.configure(device, settings_.width, settings_.height);

		renderer::Renderer renderer{ device, allocator };

		rrc::Registry rrc{};

		ecs::Scene scene{};

		createCamera(scene, rrc, settings_.width, settings_.height);
		createPointCloud(scene, rrc, core::asset("pointclouds/house.las"));
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"));

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			renderer::FrameInput frameInput{};

			transformSystem(scene, rrc);
			flyCameraSystem(scene, rrc, inputState, dt);
			uploadToGpuSystem(scene, rrc, allocator);
			buildFrameInputSytem(scene, frameInput);

			renderer.renderDebug(app::myRender, rrc, frameInput, swapchainTarget);

			window.pollEvents();

			std::string title = std::format("{} ({:.2f})", settings_.title, timer.fps(1.0f));
			window.title(title);
		}
	}

	void App::init()
	{
		std::cout << "App name: " << settings_.appName << std::endl;
		std::cout << "App version: " << settings_.appVersion << std::endl;
	}
}