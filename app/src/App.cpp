#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 
#include <cassert>

#include "app/Settings.hpp"
#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "rrc/Registry.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/Utils.hpp"
#include "core/Components.hpp"
#include "core/Systems.hpp"
#include "scene/Scene.hpp"
#include "scene/SceneSystems.hpp"
#include "scene/InputSystems.hpp"
#include "scene/RenderSystems.hpp"
#include "rc/Transform.hpp"
#include "rc/PointCloud.hpp"
#include "rc/Camera.hpp"
#include "rc/GaussianSplat.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/SwapchainTarget.hpp"
#include "renderer/FrameInput.hpp"
#include "renderer/Renderer.hpp"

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

	scene::Scene scene{ rrc };

	scene.createCamera(settings_.width, settings_.height);
	scene.createRenderable<rrc::PointCloud>(core::asset("pointclouds/house.las"));
	scene.createRenderable<rrc::PointCloud>(core::asset("pointclouds/cube.las"));

	while (!window.shouldClose())
	{
		float dt = timer.tick();

		renderer::FrameInput frameInput{};

		scene::transformSystem(scene);
		scene::flyCameraSystem(scene, inputState, dt);
		scene::uploadToGpuSystem(scene, rrc, allocator);
		scene::buildFrameInputSytem(scene, frameInput);

		renderer.render(rrc, frameInput, swapchainTarget);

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

