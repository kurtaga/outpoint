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
#include "tiles/TilesetJsonReader.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/SamplerCache.hpp"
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
#include "app/ecs/systems/RenderSubmissionSystem.hpp"
#include "app/ecs/systems/RenderSystem.hpp"
#include "app/ecs/systems/StreamRequestSystem.hpp"
#include "app/ecs/systems/StreamSystem.hpp"
#include "app/ecs/systems/CopcSystem.hpp"
#include "app/ecs/systems/GltfImportSystem.hpp"
#include "app/ecs/systems/VisibilitySystem.hpp"
#include "app/renderer/RenderGraph.hpp"
#include "app/renderer/RenderSubmission.hpp"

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
		tiles::TilesetJsonReader tilesetReader{ core::asset("tilesets/demo")};
		tiles::Tileset tileset = tilesetReader.load("tileset.json");
		std::cout << "error: " << tileset.geometricError << std::endl;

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

		renderer::SamplerCache samplerCache{ allocator };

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
		ecs::Dispatcher dispatcher{};

		ecs::Loop<Context> loop{};

		renderer::Buffer pointSizeBuffer =
			allocator.createBuffer({ sizeof(float),
				renderer::BufferUsage::Uniform });

		renderer::Buffer clodFactorBuffer =
			allocator.createBuffer({ sizeof(float),
				renderer::BufferUsage::Uniform });

		renderer::Texture temporaryColorTexture = allocator.createTexture({
			.width = settings_.width,
			.height = settings_.height,
			.format = wgpu::TextureFormat::BGRA8Unorm,
			.usage = renderer::TextureUsage::RenderTarget
			});

		renderer::Texture temporaryDepthTexture = allocator.createTexture({
			.width = settings_.width,
			.height = settings_.height,
			.format = wgpu::TextureFormat::Depth24Plus,
			.usage = renderer::TextureUsage::DepthTarget
			});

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
		loop.addService<renderer::SamplerCache>(samplerCache);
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
		loop.addSystem<GltfImportSystem>();
		loop.addSystem<StreamRequestSystem>();
		loop.addSystem<StreamSystem>();
		loop.addSystem<RenderSubmissionSystem>();
		loop.addSystem<RenderSystem>();

		//dispatcher.enqueue<CopcLoadEvent>(&copc, core::asset("ljubljana.copc.laz"));
		dispatcher.trigger(CopcLoadEvent{ &copc, core::asset("autzen-classified.copc.laz") });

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
		//auto worldTransform = rrc_.create<Transform, Matrix4>();
		world.addComponent<LocalTransform>(entity, localTrs);
		world.addComponent<WorldTransform>(entity);
		world.addComponent<DirtyTransform>(entity);
		world.addComponent<LocalBbox>(entity);
		world.addComponent<WorldBbox>(entity);
		world.addComponent<DirtyBbox>(entity);

		//auto geom = rrc.create<Points, File<Las>>(core::asset("pointclouds/planet.las"));
		/*auto transformResurce = rrc.create<Transform, Matrix4>();
		world.addComponent<PointCloud>(entity, geom, transformResurce);
		world.addComponent<Streamable>(entity);*/

		dispatcher.enqueue<GltfImportEvent>(core::asset("meshes/earth.glb"));

		while (!window.shouldClose())
		{
			float dt = timer.tick();

			window.pollEvents();

			taskScheduler.pollTasks();

			renderer::RenderSubmission submission{};
			submission.point.pointSize = settings_.pointSize;
			submission.point.clodFactor = settings_.clodFactor;

			Context context{
				submission,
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