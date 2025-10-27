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
#include "app/scene/SceneLoader.hpp"
#include "app/scene/Systems.hpp"
#include "app/renderer/Render.hpp"

#include <webgpu/webgpu_cpp.h>

#include "core/CopcLoader.hpp"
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

		core::TaskScheduler taskScheduler{ settings_.threadCount };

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

		renderer::ImGuiContext imguiContext{window.glfw(), device, swapchainTarget.formats()[0]};
		
		renderer::Renderer renderer{ device, allocator };

		renderer::VramHeap vramHeap{ allocator, 512 * 1024 * 1024, 3024ull * 1024ull * 1024ull };
		renderer::VramAllocator vramAllocator{ allocator, vramHeap };
		renderer::VramUploader vramUploader{ vramAllocator };
		renderer::VramCache vramCache{ vramUploader };

		renderer::RenderGraph renderGraph = createRenderGraph(allocator, imguiContext, timer, vramHeap);

		rrc::Registry rrc{};

		ecs::World world{};
		
		Scene scene = SceneLoader::load(core::asset("fake.json"));

		sceneImportSystem(world, scene, rrc);
		configureSystem(world, settings_);

		core::CopcLoader copcLoader{ core::asset("autzen-classified.copc.laz") };
		copcLoader.init();

		for (auto& [key, node] : copcLoader.hierarchy())
		{
		
			ecs::Entity entity = world.create();


			glm::mat4 zUpToYUpMat = glm::rotate(glm::mat4(1.0f), glm::radians(-90.0f), glm::vec3(1, 0, 0));
			glm::quat zUpToYUpQuat = glm::quat_cast(zUpToYUpMat);


			Trs rotationTrs{ .rotation = zUpToYUpQuat };
			Trs translationTrs{ .translation = -copcLoader.center()};

			glm::mat4 mat =
				glm::mat4_cast(rotationTrs.rotation) *
				glm::translate(glm::mat4(1.0f), translationTrs.translation);
			mat = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 2310.0f, 0.0f)) * mat;

			auto geometry = rrc.create<PointCloud, CopcChunk>(key);
			auto worldTransform = rrc.create<Transform, Matrix>(mat);

			world.addComponent<Renderable<PointCloud>>(entity, geometry);

			world.addComponent<LocalTransform>(entity, Trs{}, Matrix{
				mat
				}, false);
			world.addComponent<WorldTransform>(entity, worldTransform);
			world.addComponent<LocalBbox>(entity, node.bbox);
			world.addComponent<WorldBbox>(entity);
			world.addComponent<Streamable>(entity);
		}

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			window.pollEvents();

			taskScheduler.pollTasks();

			renderer::FrameInput frameInput{};

			transformSystem(world, rrc, world.root());
			bboxSystem(world, rrc);
			rtsCameraControllerSystem(world, inputState, dt);
			cameraUpdateSystem(world, rrc);
			setStreamTarget(world, rrc);
			stream(world, rrc, taskScheduler, vramCache, copcLoader);
			buildFrameInput(world, rrc, allocator, vramCache, frameInput);

			//core::time_it("transformSystem", [&] {
			//transformSystem(world, rrc, world.root());
			//	});
			//core::time_it("bboxSystem", [&] {
			//bboxSystem(world, rrc);
			//	});
			//core::time_it("rtsCameraControllerSystem", [&] {
			//rtsCameraControllerSystem(world, inputState, dt);
			//	});

			//core::time_it("cameraUpdateSystem", [&] {
			//cameraUpdateSystem(world, rrc);
			//	});

			//core::time_it("setStreamTarget", [&] {
			//setStreamTarget(world, rrc);
			//	});

			//core::time_it("stream", [&] {
			//stream(world, rrc, taskScheduler, vramCache);
			//	});

			//core::time_it("buildFrameInput", [&] {
			//buildFrameInput(world, rrc, allocator, vramCache, frameInput);
			//	});

			//imguiContext.beginFrame();

			/*core::time_it("render", [&] {
			renderer.render(renderGraph, frameInput, swapchainTarget);
				});*/
			renderer.render(renderGraph, frameInput, swapchainTarget);

			//imguiContext.endFrame();

			inputState.reset();
		}   
	}

	void App::init()
	{
		std::cout << "App name: " << settings_.appName << std::endl;
		std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;	
	}
}