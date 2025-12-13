#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 
#include <cassert>

#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "ecs/World.hpp"
#include "ecs/Dispatcher.hpp"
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
#include "app/ecs/System.hpp"
#include "app/ecs/systems/TransformSystem.hpp"
#include "app/ecs/systems/BboxSystem.hpp"
#include "app/ecs/systems/CameraSyncSystem.hpp"
#include "app/ecs/systems/CameraControllerSystem.hpp"
#include "app/ecs/systems/FrameBuildSystem.hpp"
#include "app/ecs/systems/RenderSystem.hpp"
#include "app/ecs/systems/StreamRequestSystem.hpp"
#include "app/ecs/systems/StreamSystem.hpp"
#include "app/ecs/systems/CopcSystem.hpp"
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

		//renderer::VramHeap vramHeap{ allocator, 6 * 1024 * 1024, 6 * 1024 * 1024 };
		renderer::VramHeap vramHeap{ allocator, 512 * 1024 * 1024, 3024ull * 1024ull * 1024ull };
		renderer::VramAllocator vramAllocator{ allocator, vramHeap };
		renderer::VramUploader vramUploader{ vramAllocator };
		renderer::VramCache vramCache{ vramUploader };

		core::Copc copc{};

		rrc::Registry rrc{};

		ecs::World world{};
		ecs::Dispatcher dispatcher{};

		ecs::Loop<Context> loop{};

		renderer::Buffer pointSizeBuffer =
			allocator.createBuffer(sizeof(float),
				renderer::BufferUsage::Uniform);

		renderer::Buffer clodFactorBuffer =
			allocator.createBuffer(sizeof(float),
				renderer::BufferUsage::Uniform);

			renderer::Texture temporaryColorTexture = allocator.createTexture(settings_.width, settings_.height, wgpu::TextureFormat::BGRA8Unorm,
				wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);

			renderer::Texture temporaryDepthTexture = allocator.createTexture(settings_.width, settings_.height, wgpu::TextureFormat::Depth24Plus,
				wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);

		renderer::RenderGraph renderGraph = createRenderGraph(allocator, imguiContext,
			timer, threadPool, vramHeap, loop, settings_.maxPointCount, settings_.pointSize, settings_.clodFactor,
			pointSizeBuffer, clodFactorBuffer,
			temporaryColorTexture, temporaryDepthTexture);

		// Bind services that will be used in systems
		loop.addService<Settings>(settings_);
		loop.addService<ecs::World>(world);
		loop.addService<ecs::Dispatcher>(dispatcher);
		loop.addService<rrc::Registry>(rrc);
		loop.addService<core::InputState>(inputState);
		loop.addService<core::TaskScheduler>(taskScheduler);
		loop.addService<core::Copc>(copc);
		loop.addService<renderer::SwapchainTarget>(swapchainTarget);
		loop.addService<renderer::Allocator>(allocator);
		loop.addService<renderer::VramCache>(vramCache);
		loop.addService<renderer::Renderer>(renderer);
		loop.addService<renderer::RenderGraph>(renderGraph);

		// Add systems that will run in loop
		loop.addSystem<CameraControllerSystem>();
		loop.addSystem<TransformSystem>();
		loop.addSystem<BboxSystem>();
		loop.addSystem<CameraSyncSystem>();
		loop.addSystem<VisibilitySystem>();
		loop.addSystem<CopcSystem>();
		loop.addSystem<StreamRequestSystem>();
		loop.addSystem<StreamSystem>();
		loop.addSystem<FrameBuildSystem>();
		loop.addSystem<RenderSystem>();

		//dispatcher.enqueue<CopcLoadEvent>(&copc, core::asset("ljubljana.copc.laz"));
		//dispatcher.trigger(CopcLoadEvent{ &copc, core::asset("autzen-classified.copc.laz") });

		ecs::Entity activeCameraEntity = world.create();

		auto camera = rrc.create<Camera, CameraUniform>();

		float aspectRatio =
			static_cast<float>(settings_.width) / static_cast<float>(settings_.height);

		world.addComponent<ActiveCamera>(activeCameraEntity, camera);
		// TODO: fov is not working in the shader, also viewport as vec2 - not great  
		world.addComponent<CameraParams>(activeCameraEntity, settings_.fov,
			settings_.near, settings_.far, settings_.width, settings_.height);
		world.addComponent<RtsCameraController>(activeCameraEntity);
		world.addComponent<LocalTransform>(activeCameraEntity);
		world.addComponent<WorldTransform>(activeCameraEntity);

		ecs::Entity entity = world.create();

		Trs localTrs;
		localTrs.scale = glm::vec3{ 632.0f, 632.0f, 632.0f };
		//auto worldTransform = rrc_.create<Transform, Matrix>();
		world.addComponent<LocalTransform>(entity, localTrs);
		world.addComponent<WorldTransform>(entity);
		world.addComponent<DirtyTransform>(entity);
		world.addComponent<LocalBbox>(entity);
		world.addComponent<WorldBbox>(entity);
		world.addComponent<DirtyBbox>(entity);

		auto geom = rrc.create<PointCloud, File<Las>>(core::asset("pointclouds/planet.las"));
		auto transformResurce = rrc.create<Transform, Matrix>();
		world.addComponent<Renderable<PointCloud>>(entity, geom, transformResurce, 100.0f);
		world.addComponent<Streamable>(entity);

		{
			ecs::Entity meshEntity = world.create();

			Trs localTrs;
			localTrs.scale = glm::vec3{ 32.0f, 32.0f, 32.0f };
			//auto worldTransform = rrc_.create<Transform, Matrix>();
			world.addComponent<LocalTransform>(meshEntity, localTrs);
			world.addComponent<WorldTransform>(meshEntity);
			world.addComponent<DirtyTransform>(meshEntity);
			world.addComponent<LocalBbox>(meshEntity);
			world.addComponent<WorldBbox>(meshEntity);
			world.addComponent<DirtyBbox>(meshEntity);

			CpuMesh cpuMesh{
				.vertices = {
					// 0: +Y
					{{ 0,  1,  0}, { 0,  1,  0}, 0xFFFF0000},

					// 1: -Y
					{{ 0, -1,  0}, { 0, -1,  0}, 0x00FF00FF},

					// 2: +X
					{{ 1,  0,  0}, { 1,  0,  0}, 0xFFFFFFFF},

					// 3: -X
					{{-1,  0,  0}, {-1,  0,  0}, 0xFFFFFFFF},

					// 4: +Z
					{{ 0,  0,  1}, { 0,  0,  1}, 0xFFFFFFFF},

					// 5: -Z
					{{ 0,  0, -1}, { 0,  0, -1}, 0xFFFFFFFF},
				},
				.indices = {
					// +Y (top hemisphere)
					0, 3, 4,
					0, 4, 2,
					0, 2, 5,
					0, 5, 3,

					// -Y (bottom hemisphere)
					1, 4, 3,
					1, 2, 4,
					1, 5, 2,
					1, 3, 5,
				}
			};

			auto meshGeom = rrc.create<Mesh, CpuMesh>(cpuMesh);
			auto transformResurce = rrc.create<Transform, Matrix>();
			world.addComponent<Renderable<Mesh>>(meshEntity, meshGeom, transformResurce, 100.0f);
			world.addComponent<Streamable>(meshEntity, StreamResidency::Cpu);
		}

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			window.pollEvents();

			taskScheduler.pollTasks();

			renderer::FrameInput frameInput{};
			frameInput.pointSize = settings_.pointSize;
			frameInput.clodFactor = settings_.clodFactor;

			Context context{
				frameInput,
				rrc.get<app::CameraUniform>(
					world.getComponent<ActiveCamera>(activeCameraEntity).resource
				),
				dt
			};

			loop.run(context);

			inputState.reset();
		}   
	}


	void App::init()
	{
		std::cout << "App name: " << settings_.appName << std::endl;
		std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;	
	}
}