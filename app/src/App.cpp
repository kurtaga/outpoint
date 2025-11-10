#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 
#include <cassert>

#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "ecs/World.hpp"
#include "ecs/Loop.hpp"
#include "rrc/Registry.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/ThreadPool.hpp"
#include "core/Copc.hpp"
#include "core/Utils.hpp"
#include "core/TaskScheduler.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/VramHeap.hpp"
#include "renderer/VramAllocator.hpp"
#include "renderer/VramUploader.hpp"
#include "renderer/VramCache.hpp"
#include "renderer/SwapchainTarget.hpp"
#include "renderer/Renderer.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPass.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/ImGuiContext.hpp"

#include "app/Settings.hpp"
#include "app/ecs/systems/TransformSystem.hpp"
#include "app/ecs/systems/BboxSystem.hpp"
#include "app/ecs/systems/CameraSyncSystem.hpp"
#include "app/ecs/systems/CameraControllerSystem.hpp"
#include "app/ecs/systems/FrameBuildSystem.hpp"
#include "app/ecs/systems/RenderSystem.hpp"
#include "app/ecs/systems/StreamTargetSystem.hpp"
#include "app/ecs/systems/StreamSystem.hpp"
#include "app/ecs/systems/CopcSystem.hpp"
#include "app/ecs/systems/LodSystem.hpp"
#include "app/ecs/systems/VisibilitySystem.hpp"
#include "app/renderer/Render.hpp"

#include <webgpu/webgpu_cpp.h>

#include "core/AABB.hpp"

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

		core::ThreadPool threadPool{ settings_.threadCount };

		core::TaskScheduler taskScheduler{ threadPool };

		platform::Window window = platform::Window({
			.width = settings_.width,
			.height = settings_.height,
			.title = settings_.title
			});

		window.bind(inputState);
		window.init();

		renderer::WgpuContext wgpu{};

		renderer::Surface surface{ wgpu.instance(), window.hwnd(), window.hinstance() };

		renderer::Device device{ wgpu, &surface };

		renderer::Allocator allocator{ wgpu, device };

		renderer::SwapchainTarget swapchainTarget{ surface };
		swapchainTarget.configure(device, allocator, settings_.width, settings_.height);

		renderer::ImGuiContext imguiContext{ window.glfw(), device, swapchainTarget.formats()[0] };

		renderer::Renderer renderer{ device, allocator };

		renderer::VramHeap vramHeap{ allocator, 512 * 1024 * 1024, 3024ull * 1024ull * 1024ull };
		renderer::VramAllocator vramAllocator{ allocator, vramHeap };
		renderer::VramUploader vramUploader{ vramAllocator };
		renderer::VramCache vramCache{ vramUploader };

		core::Copc copc{};

		rrc::Registry rrc{};

		ecs::World world{};

		ecs::Loop<SystemState> loop{};
		loop.addSystem<TransformSystem>();
		loop.addSystem<BboxSystem>();
		loop.addSystem<CameraSyncSystem>();

		renderer::RenderGraph renderGraph = createRenderGraph(allocator, imguiContext,
			timer, threadPool, vramHeap, loop, settings_.pointSize, settings_.clodFactor);

		CopcSystem copcSystem{ world, rrc, copc };
		copcSystem.addInstance(core::asset("ljubljana.copc.laz"));
		//copcSystem.addInstance(core::asset("autzen-classified.copc.laz"));
		//copcSystem.addInstance(core::asset("4-8-6-8.laz"));

		//CameraSyncSystem cameraSyncSystem{ world, rrc };
		CameraControllerSystem cameraControllerSystem{ world };

		VisibilitySystem visibilitySystem{ world, rrc };
		LodSystem lodSystem{ world, rrc };
		
		StreamTargetSystem streamTargetSystem{ world };
		StreamSystem streamSystem{ world, rrc, taskScheduler, copc, vramCache };

		FrameBuildSystem frameBuildSystem{ world, rrc, allocator, vramCache };
		RenderSystem renderSystem{ renderer };

		ecs::Entity activeCameraEntity = world.create();

		auto camera = rrc.create<Camera, CameraState>();

		float aspectRatio =
			static_cast<float>(settings_.width) / static_cast<float>(settings_.height);

		world.addComponent<ActiveCamera>(activeCameraEntity, camera);
		// TODO: fov is not working in the shader, also viewport as vec2 - not great  
		world.addComponent<CameraParams>(activeCameraEntity, settings_.fov, settings_.near, settings_.far,
			glm::vec2{settings_.width, settings_.height}, aspectRatio);
		world.addComponent<RtsCameraController>(activeCameraEntity);
		world.addComponent<LocalTransform>(activeCameraEntity);
		world.addComponent<WorldTransform>(activeCameraEntity);

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			window.pollEvents();

			taskScheduler.pollTasks();

			renderer::FrameInput frameInput{};
			frameInput.pointSize = settings_.pointSize;
			frameInput.clodFactor = settings_.clodFactor;

			cameraControllerSystem.update(inputState, dt);

			//transformSystem.update();
			SystemState systemState{
				world,
				rrc,
				renderer,
				inputState,
				rrc.get<app::CameraState>(
					world.getComponent<ActiveCamera>(activeCameraEntity).resource
				),
				dt
			};

			loop.run(systemState);

			CameraState& cameraState =
				rrc.get<app::CameraState>(
					world.getComponent<ActiveCamera>(activeCameraEntity).resource
				);

			core::time_it("visibility",
				[&]() {
					visibilitySystem.update(cameraState); });

			core::time_it("copc",
				[&]() {
			copcSystem.update(cameraState); });

			core::time_it("target",
				[&]() {
					streamTargetSystem.update(); });
			core::time_it("stream",
				[&]() {
					streamSystem.update(); });
			

			core::time_it("frame build",
				[&]() {
					frameBuildSystem.update(frameInput); });
			core::time_it("render",
				[&]() {
			renderSystem.update(renderGraph, frameInput, swapchainTarget); });

			inputState.reset();
		}   
	}

	void App::init()
	{
		std::cout << "App name: " << settings_.appName << std::endl;
		std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;	
	}
}