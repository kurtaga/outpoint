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
#include "renderer/Renderer.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPass.hpp"
#include "renderer/RenderPassBuilder.hpp"

#include "app/Settings.hpp"
#include "app/scene/Systems.hpp"
#include "app/scene/Factories.hpp"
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
		swapchainTarget.configure(device, allocator, settings_.width, settings_.height);

		renderer::Renderer renderer{ device, allocator };

		rrc::Registry rrc{};

		ecs::Scene scene{};

		ecs::Entity root = scene.root();
		auto global = rrc.load<Transform>();
		scene.addComponent<LocalTransform>(root);
		scene.addComponent<WorldTransform>(root, global);

		createCamera(scene, rrc, settings_.width, settings_.height);
		//createPointCloud(scene, rrc, core::asset("pointclouds/GKOT_461_100.laz"), { 0, 0, 0 }, { 1, 0, 0, 0 }, { 0.1, 0.1, 0.1 });
		//createPointCloud(scene, rrc, core::asset("pointclouds/GKOT_460_103.laz"), { 100, 0, 0 }, { 1, 0, 0, 0 }, { 0.1, 0.1, 0.1 });
		//createPointCloud(scene, rrc, core::asset("pointclouds/GKOT_462_102.laz"), { 0, 100, 0 }, { 1, 0, 0, 0 }, { 0.1, 0.1, 0.1 });
		//createPointCloud(scene, rrc, core::asset("pointclouds/ljubljana.las"), { 10, -100, 0 }, { 1, 0, 0, 0 }, {1, 1, 1 });
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"), { 100, 100, 0 }, { 1, 0, 0, 0 }, {90, 90, 15 });
		createPointCloud(scene, rrc, core::asset("pointclouds/house.las"), {20, 40, 0}, {1, 0, 0, 0}, {2.5, 1.5, 1.5});
		createPointCloud(scene, rrc, core::asset("pointclouds/house.las"), { 0, -5, -20 }, { 1, 0, 0, 0 }, {1.5, 1.5, 1.5});
		createPointCloud(scene, rrc, core::asset("pointclouds/house.las"), { -30, -5, -20 }, { 1, 0, 0, 0 }, {1.5, 1.5, 1.5});
		createPointCloud(scene, rrc, core::asset("pointclouds/house.las"), { 30, -5, -20 }, { 1, 0, 0, 0 }, {5.5, 1.5, 1.5});
		createPointCloud(scene, rrc, core::asset("pointclouds/house.las"), { 0, -50, -20 }, { 1, 0, 0, 0 }, {1.5, 1.5, 1.5});
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"), { 0, 20, 0 }, { 1, 0, 0, 0 }, {2, 5, 2});
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"), { 30, 0, 0 }, { 1, 0, 0, 0 }, {7, 4, 2});
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"), { 70, 0, 40 }, { 1, 0, 0, 0 }, {10, 10, 10});
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"), { 30, 0, 40 }, { 1, 0, 0, 0 }, {10, 10, 10});
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"), { 0, 20, 140 }, { 1, 0, 0, 0 }, {20, 10, 10});
		createPointCloud(scene, rrc, core::asset("pointclouds/cube.las"), { 10, 0, -40 }, { 1, 0, 0, 0 }, {10, 10, 10});
		createGaussianSplat(scene, rrc, core::asset("splats/nike.splat"), { 0, -5, -20 }, { 1, 0, 0, 0 }, { 1, 1, 1 });
		createGaussianSplat(scene, rrc, core::asset("splats/plush.splat"), { 0, -5, 0 }, { 1, 0, 0, 0 }, { 1.5, 1.5, 1.5 });

		renderer::RenderGraph renderGraph = createRenderGraph();

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			renderer::FrameInput frameInput{};

			transformSystem(scene, rrc, scene.root());
			flyCameraSystem(scene, rrc, inputState, dt);
			uploadToGpuSystem(scene, rrc, allocator, device);
			buildRenderInputSytem(scene, rrc, frameInput);

			renderer.render(renderGraph, frameInput, swapchainTarget);

			window.pollEvents();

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