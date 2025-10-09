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
#include "core/Units.hpp"
#include "core/TaskScheduler.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Vram.hpp"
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

	inline void profileVramHeapWithGPUWait(renderer::Allocator& allocator, wgpu::Queue queue, std::atomic<bool>& done)
	{
		constexpr int N = 3500;
		constexpr uint64_t SIZE = 256000;
		std::vector<uint8_t> fakeData(SIZE, 42);

		renderer::VramHeap heap{ allocator, 250 * 1024 * 1024, 1000 * 1024 * 1024 };

		auto cpuStart = std::chrono::high_resolution_clock::now();

		for (int i = 0; i < N; i++)
		{
			auto segOpt = heap.allocate(renderer::BufferUsage::Vertex, SIZE);
			/*if (!segOpt)
				continue;*/

			renderer::VramSegment seg = segOpt.value();
			renderer::Buffer& dst = seg.page->buffer();

			allocator.writeBuffer(dst, fakeData.data(), seg.offset, SIZE);

		/*	if (i % 8 == 0)
				heap.free(seg);*/
		}

		auto cpuEnd = std::chrono::high_resolution_clock::now();
		double cpuMs = std::chrono::duration<double, std::milli>(cpuEnd - cpuStart).count();

		std::cout << "[VramHeap] CPU issued " << N
			<< " uploads in " << cpuMs << " ms ("
			<< (cpuMs / N) << " ms each)\n";

		auto gpuStart = std::chrono::high_resolution_clock::now();

		queue.OnSubmittedWorkDone(
			wgpu::CallbackMode::AllowProcessEvents,
			[&done, gpuStart](wgpu::QueueWorkDoneStatus status) {
				auto gpuEnd = std::chrono::high_resolution_clock::now();
				double gpuMs = std::chrono::duration<double, std::milli>(gpuEnd - gpuStart).count();

				if (status == wgpu::QueueWorkDoneStatus::Success)
					std::cout << "Gpu with heap finished all submitted uploads in "
					<< gpuMs << " ms\n";
				else
					std::cout << "GPU work failed or device lost\n";

				done = true;
			});

		//heap.print();
	}


	inline void profileNoHeapWithGPUWait(renderer::Allocator& allocator, wgpu::Queue queue, std::atomic<bool>& done)
	{
		constexpr int N = 3500;
		constexpr uint64_t SIZE = 256000;
		std::vector<uint8_t> fakeData(SIZE, 42);

		auto cpuStart = std::chrono::high_resolution_clock::now();

		for (int i = 0; i < N; i++)
		{
			renderer::Buffer tmp = allocator.createBuffer(
				SIZE, renderer::BufferUsage::Vertex
			);

			allocator.writeBuffer(tmp, fakeData.data(), 0, SIZE);
		}

		auto cpuEnd = std::chrono::high_resolution_clock::now();
		double cpuMs = std::chrono::duration<double, std::milli>(cpuEnd - cpuStart).count();

		std::cout << "[NoHeap] CPU issued " << N
			<< " uploads in " << cpuMs << " ms ("
			<< (cpuMs / N) << " ms each)\n";

		auto gpuStart = std::chrono::high_resolution_clock::now();

		queue.OnSubmittedWorkDone(
			wgpu::CallbackMode::AllowProcessEvents,
			[&done, gpuStart](wgpu::QueueWorkDoneStatus status) {
				auto gpuEnd = std::chrono::high_resolution_clock::now();
				double gpuMs = std::chrono::duration<double, std::milli>(gpuEnd - gpuStart).count();

				if (status == wgpu::QueueWorkDoneStatus::Success)
					std::cout << "Gpu with no heap finished all submitted uploads in "
					<< gpuMs << " ms\n";
				else
					std::cout << "GPU work failed or device lost\n";

				done = true;
			});
	}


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
		
		// Now measure no-heap (GPU is clean)
		std::atomic<bool> noHeapDone = false;
		profileNoHeapWithGPUWait(allocator, device.queue(), noHeapDone);

		while (!noHeapDone) {
			device.handle().Tick();
			wgpu.instance().ProcessEvents();
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}

		std::atomic<bool> heapDone = false;

		profileVramHeapWithGPUWait(allocator, device.queue(), heapDone);

		// Wait for GPU to finish heap uploads
		while (!heapDone) {
			device.handle().Tick();
			wgpu.instance().ProcessEvents();
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}

		
		/*renderer::VramHeap heap{ allocator, 1024, 10 * 1024 };
		
		renderer::VramSegment seg000 = heap.allocate(renderer::BufferUsage::Vertex, 978).value();
		renderer::VramSegment seg00 = heap.allocate(renderer::BufferUsage::Vertex, 2048).value();
		renderer::VramSegment seg0 = heap.allocate(renderer::BufferUsage::Vertex, 2048).value();
		renderer::VramSegment seg1 = heap.allocate(renderer::BufferUsage::Vertex, 256).value();
		renderer::VramSegment seg2 = heap.allocate(renderer::BufferUsage::Vertex, 256).value();
		renderer::VramSegment seg3 = heap.allocate(renderer::BufferUsage::Vertex, 256).value();
		renderer::VramSegment seg4 = heap.allocate(renderer::BufferUsage::Vertex, 256).value();
		renderer::VramSegment seg5 = heap.allocate(renderer::BufferUsage::Vertex, 256).value();
		renderer::VramSegment seg6 = heap.allocate(renderer::BufferUsage::Vertex, 256).value();
		renderer::VramSegment seg7 = heap.allocate(renderer::BufferUsage::Vertex, 256).value();
		renderer::VramSegment seg8 = heap.allocate(renderer::BufferUsage::Storage, 256).value();
		renderer::VramSegment seg9 = heap.allocate(renderer::BufferUsage::Storage, 256).value();
		renderer::VramSegment seg10 = heap.allocate(renderer::BufferUsage::Storage, 256).value();
		renderer::VramSegment seg11 = heap.allocate(renderer::BufferUsage::Uniform, 256).value();
		renderer::VramSegment seg12 = heap.allocate(renderer::BufferUsage::Uniform, 256).value();
		renderer::VramSegment seg13 = heap.allocate(renderer::BufferUsage::Uniform, 256).value();
		renderer::VramSegment seg14 = heap.allocate(renderer::BufferUsage::Uniform, 256).value();
		renderer::VramSegment seg15 = heap.allocate(renderer::BufferUsage::Uniform, 128).value();
		renderer::VramSegment seg16 = heap.allocate(renderer::BufferUsage::Uniform, 512).value();
		renderer::VramSegment seg17 = heap.allocate(renderer::BufferUsage::Uniform, 256).value();

		heap.free(seg00);*/
		//heap.cleanup();
		//heap.free(seg6);
		//heap.free(seg8);
		//heap.free(seg12);
		//heap.free(seg15);

		/*renderer::VramSegment seg5 = heap.allocate(256).value();*/

		//heap.print();
		//Scene scene = SceneLoader::load(core::asset("scene.json"));

		//renderer::BufferSegmentPool vertexPool{ allocator, renderer::BufferUsage::Vertex, 512000000 };
		//renderer::BufferHeap bufferHeap{ device, allocator, 1_MB, 2_MB};
		//renderer::BufferCache bufferCache{ bufferHeap };

		////bufferCache.allocate(renderer::BufferUsage::Vertex, 500);

		//sceneImportSystem(world, scene, rrc);
		//configureSystem(world, settings_);

		while (!window.shouldClose())
		{
			device.handle().Tick();
			wgpu.instance().ProcessEvents();
		//	float dt = timer.tick();

		//	window.pollEvents();

		//	taskScheduler.pollTasks();

		//	renderer::FrameInput frameInput{};

		//	transformSystem(world, rrc, world.root());
		//	bboxSystem(world, rrc);

		//	rtsCameraControllerSystem(world, inputState, dt);
		//	cameraUpdateSystem(world, rrc);
	 //       //flyCameraControllerSystem(world, rrc, inputState, dt);

		//	streamTargetSystem(world, rrc);
	 //       streamingSystem(world, rrc, allocator, taskScheduler, bufferCache);
	 //       cullingSystem(world, rrc);
	 //       frameUploadSystem(world, rrc, allocator, device);

	 //       frameInputSystem(world, rrc, frameInput);

		//	renderer.render(renderGraph, frameInput, swapchainTarget);

		//	std::string title = std::format("{} ({:.2f})", settings_.title, timer.fps(1.0f));
		//	window.title(title);

		//	inputState.reset();
		//	bufferCache.tick();

		}
	}

	void App::init()
	{
		std::cout << "App name: " << settings_.appName << std::endl;
		std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
	}
}