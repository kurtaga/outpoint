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
	inline void printVramSnapshot(const renderer::VramSnapshot& snap)
	{
		std::cout << "\n=== VRAM SNAPSHOT ===\n";
		std::cout << "Total Handles: " << snap.numberOfHandles << "\n";

		// Heap summary
		const auto& heap = snap.heap;
		std::cout << "\n-- Heap Summary --\n";
		std::cout << "Min Page Size: " << heap.minPageSize << " bytes\n";
		std::cout << "Max Heap Size: " << heap.maxHeapSize << " bytes\n";
		std::cout << "Current Heap Size: " << heap.currentHeapSize << " bytes\n";
		std::cout << "Total Bytes: " << heap.totalBytes << " | Used Bytes: " << heap.usedBytes
			<< " | Utilization: " << std::fixed << std::setprecision(2)
			<< (heap.utilization * 100.0f) << "%\n";
		std::cout << "Number of Pools: " << heap.numberOfPools << "\n";

		// Pool details
		for (const auto& pool : heap.pools)
		{
			std::cout << "\n  Pool (usage=" << static_cast<int>(pool.usage) << ")\n";
			std::cout << "    Pages: " << pool.numberOfPages
				<< " | Used: " << pool.usedBytes << " / " << pool.totalBytes
				<< " (" << std::fixed << std::setprecision(2) << pool.utilization * 100.0f << "%)"
				<< "\n    Largest Free Range: " << pool.largestFreeRange
				<< " | Avg Frag: " << pool.avgFragmentation
				<< " | Max Frag: " << pool.maxFragmentation << "\n";

			for (size_t i = 0; i < pool.pages.size(); ++i)
			{
				const auto& page = pool.pages[i];
				std::cout << "      Page[" << i << "] usage=" << static_cast<int>(page.usage)
					<< " | Used " << page.usedBytes << "/" << page.totalBytes
					<< " (" << std::fixed << std::setprecision(2)
					<< page.utilization * 100.0f << "%)"
					<< " | Frag=" << page.fragmentation << "\n";

				std::cout << "        Free ranges: ";
				for (const auto& range : page.freeRanges)
				{
					std::cout << "[" << range.offset << " -> " << (range.offset + range.size)
						<< " (" << range.size << ")] ";
				}
				std::cout << "\n";
			}
		}

		// Residency summary
		const auto& res = snap.residency;
		std::cout << "\n-- Residency Summary --\n";
		std::cout << "Current Tick: " << res.currentTick << "\n";
		std::cout << "Resident Segments: " << res.residents << "\n";

		for (const auto& [usage, accesses] : res.lastAccesses)
		{
			std::cout << "  Usage " << static_cast<int>(usage)
				<< ": " << accesses.size() << " segments [";
			for (float norm : accesses)
				std::cout << std::fixed << std::setprecision(2) << norm << " ";
			std::cout << "]\n";
		}

		std::cout << "=======================\n" << std::endl;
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

		renderer::Vram vram{ allocator, 1024 * 1024, 10 * 1024 * 1024 }; // 1 MB pages, 10 MB total

		renderer::RenderGraph renderGraph = createRenderGraph(allocator, vram);

		rrc::Registry rrc{};

		ecs::World world{};
		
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