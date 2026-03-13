#include "app/App.hpp"

#include <iostream>
#include <thread>
#include <chrono>
#include <random>
#include <numeric>
#include <vector>
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <entt/entt.hpp>

#include "platform/Glfw.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/TimePlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/GlfwPlugin.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/PipelinedPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/OrbitCameraPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "tiles3d/Tiles3dPlugin.hpp"
#include "renderer/BufferAllocator.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "core/Log.hpp"
#include "core/Time.hpp"

namespace
{

void print_frame_time(core::Time& time)
{
	//OP_LOG_INFO("dt: {:.2f} ms  fps: {:.1f}", time.dtMs(), time.averageFps());
}

void on_tileset_loaded(entt::registry& registry,
	const tiles3d::Tileset3dLoadEvent& event)
{
	for (auto [entity, orbit] :
		registry.view<engine::OrbitCameraControl>().each())
	{
		// Camera orbits around tileset center in ECEF.
		// Camera-relative rendering in Prepare handles precision.
		orbit.target = event.center;
		orbit.up = glm::normalize(event.center); // ECEF: surface up is radial
	}
}

// ---------------------------------------------------------------------------
// Synthetic point cloud hierarchy for CLOD visualization.
// ---------------------------------------------------------------------------

constexpr uint32_t pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
{
	return uint32_t(r) | (uint32_t(g) << 8) | (uint32_t(b) << 16) | (uint32_t(a) << 24);
}

struct SyntheticLevel
{
	renderer::Buffer buffer;
	uint32_t count = 0;
	float pointSpacingMeters = 1.0f;
};

struct SyntheticPointCloudData
{
	std::vector<SyntheticLevel> levels;

	SyntheticPointCloudData() = default;
	SyntheticPointCloudData(const SyntheticPointCloudData&) = delete;
	SyntheticPointCloudData& operator=(const SyntheticPointCloudData&) = delete;
	SyntheticPointCloudData(SyntheticPointCloudData&&) noexcept = default;
	SyntheticPointCloudData& operator=(SyntheticPointCloudData&&) noexcept = default;
};

void init_synthetic_point_cloud(entt::registry& render)
{
	auto& device = render.ctx().get<renderer::Device>();

	// Grid hierarchy on a flat XZ plane centered at origin.
	// 5 LOD levels with power-of-two spacing.
	// Each point belongs to the coarsest level whose grid it lands on.
	constexpr float baseSpacing = 1.0f;
	constexpr int gridSize = 800; // 800 * 0.25 = 200m extent
	constexpr int levelCount = 5;
	constexpr int strides[levelCount] = { 16, 8, 4, 2, 1 };
	constexpr float spacings[levelCount] = { 16.0f, 8.0f, 4.0f, 2.0f, 1.0f };
	constexpr uint32_t colors[levelCount] = {
		pack_rgba(0, 0, 0),
		pack_rgba(0, 0, 0),
		pack_rgba(0, 0, 0),
		pack_rgba(0, 0, 0),
		pack_rgba(0, 0, 0),
	};

	std::vector<std::vector<engine::Point>> levelPoints(levelCount);

	float halfExtent = gridSize * baseSpacing * 0.5f;

	for (int j = 0; j < gridSize; ++j)
	{
		for (int i = 0; i < gridSize; ++i)
		{
			// Assign to coarsest matching level.
			int level = levelCount - 1;
			for (int l = 0; l < levelCount; ++l)
			{
				if (i % strides[l] == 0 && j % strides[l] == 0)
				{
					level = l;
					break;
				}
			}

			float x = i * baseSpacing - halfExtent;
			float z = j * baseSpacing - halfExtent;

			levelPoints[level].push_back(engine::Point{
				.position = glm::vec3(x, 0.0f, z),
				.rgba8 = colors[level]
			});
		}
	}

	auto& data = render.ctx().emplace<SyntheticPointCloudData>();

	uint32_t totalPoints = 0;
	for (int l = 0; l < levelCount; ++l)
	{
		auto& pts = levelPoints[l];
		if (pts.empty()) continue;

		renderer::Buffer buffer = device.createBuffer(renderer::BufferDesc{
			.size = pts.size() * sizeof(engine::Point),
			.usage = renderer::BufferUsage::Vertex,
			.label = "synthetic_level"
		});

		device.writeBuffer(buffer, 0,
			std::as_bytes(std::span{ pts }));

		totalPoints += static_cast<uint32_t>(pts.size());
		data.levels.push_back(SyntheticLevel{
			.buffer = std::move(buffer),
			.count = static_cast<uint32_t>(pts.size()),
			.pointSpacingMeters = spacings[l]
		});
	}

	OP_LOG_INFO("Synthetic point cloud: {} levels, {} total points",
		data.levels.size(), totalPoints);
}

void extract_synthetic_point_cloud(entt::registry& render,
	entt::registry*& main)
{
	auto* data = render.ctx().find<SyntheticPointCloudData>();
	if (!data) return;

	// Find render camera entities via main world sync mapping.
	std::vector<entt::entity> renderCameras;
	auto cameras = main->view<engine::ActiveCamera>();
	for (auto camEntity : cameras)
	{
		auto* synced =
			main->try_get<engine::SyncedTo<engine::Render>>(camEntity);
		if (synced)
			renderCameras.push_back(synced->entity);
	}
	if (renderCameras.empty()) return;

	for (auto& level : data->levels)
	{
		auto entity = render.create();
		render.emplace<engine::Temporary>(entity);
		render.emplace<engine::ExtractedPointCloud>(entity,
			engine::ExtractedPointCloud{
				.points = renderer::BufferSpan{
					&level.buffer,
					0,
					static_cast<uint64_t>(level.count) * sizeof(engine::Point)
				},
				.count = level.count,
				.pointSpacingMeters = level.pointSpacingMeters,
				.localToWorldMatrix = glm::dmat4(1.0)
			});

		for (auto cam : renderCameras)
		{
			auto& visible = render.get_or_emplace<
				engine::RenderVisibleEntities>(cam);
			visible.entities[engine::PointCloudClass]
				.push_back(entity);
		}
	}
}

void benchmark_suballocator(entt::registry& registry)
{
	auto& device = registry.ctx().get<renderer::Device>();

	// Simulate tile streaming: many small vertex buffers of varying sizes.
	constexpr int N = 2000;
	constexpr uint64_t minSize = 128 * 1024; 
	constexpr uint64_t maxSize = 5 * 1024 * 1024;  

	std::mt19937 rng(42);
	std::uniform_int_distribution<uint64_t> sizeDist(minSize, maxSize);

	std::vector<uint64_t> sizes(N);



	// --- Benchmark 1: device.createBuffer (one buffer per allocation) ---
	for (auto& s : sizes) s = sizeDist(rng);
	{
		std::vector<renderer::Buffer> buffers;
		buffers.reserve(N);

		auto t0 = std::chrono::high_resolution_clock::now();

		for (int i = 0; i < N; ++i)
		{
			buffers.push_back(device.createBuffer(renderer::BufferDesc{
				.size = sizes[i],
				.usage = renderer::BufferUsage::Storage,
				.label = "bench_direct"
			}));
		}

		auto t1 = std::chrono::high_resolution_clock::now();

		// Free all.
		buffers.clear();

		auto t2 = std::chrono::high_resolution_clock::now();

		double allocMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
		double freeMs = std::chrono::duration<double, std::milli>(t2 - t1).count();

		uint64_t totalBytes = std::accumulate(sizes.begin(), sizes.end(), uint64_t(0));

		OP_LOG_INFO("=== Direct createBuffer ===");
		OP_LOG_INFO("  {} allocations, {:.1f} MB total", N, totalBytes / (1024.0 * 1024.0));
		OP_LOG_INFO("  Alloc: {:.3f} ms ({:.1f} us/alloc)", allocMs, allocMs * 1000.0 / N);
		//OP_LOG_INFO("  Free:  {:.3f} ms ({:.1f} us/free)", freeMs, freeMs * 1000.0 / N);
		OP_LOG_INFO("  Free:  {:.3f} ms ({:.1f} ns/free)", freeMs, freeMs * 1e6 / N);
	}


	// Flush deferred GPU deletions: submit empty work to advance serial, then tick.
	{
		auto encoder = device.createCommandEncoder("flush");
		wgpu::CommandBuffer cmd = encoder.Finish();
		device.submit({ &cmd, 1 });
		std::this_thread::sleep_for(std::chrono::seconds(2));
		device.handle().Tick();
	}

	for (auto& s : sizes) s = sizeDist(rng);
	// --- Benchmark 2: suballocator ---
	{
		renderer::BufferAllocator allocator(device, renderer::BufferArenaConfig{
			.minPageSizeBytes = 16 * 1024 * 1024,      // 32 MB pages
			.maxCapacityBytes = 12ULL * 1024 * 1024 * 1024, // 8 GB cap
			});

		std::vector<renderer::BufferAllocation> allocs;
		allocs.reserve(N);

		auto t0 = std::chrono::high_resolution_clock::now();

		for (int i = 0; i < N; ++i)
		{
			auto alloc = allocator.allocate(renderer::BufferUsage::Vertex, sizes[i]);
			if (alloc) allocs.push_back(std::move(*alloc));
		}

		auto t1 = std::chrono::high_resolution_clock::now();

		// Free all.
		allocs.clear();

		auto t2 = std::chrono::high_resolution_clock::now();

		double allocMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
		double freeMs = std::chrono::duration<double, std::milli>(t2 - t1).count();

		uint64_t totalBytes = std::accumulate(sizes.begin(), sizes.end(), uint64_t(0));

		OP_LOG_INFO("=== Suballocator ===");
		OP_LOG_INFO("  {} allocations, {:.1f} MB total", N, totalBytes / (1024.0 * 1024.0));
		OP_LOG_INFO("  Alloc: {:.3f} ms ({:.1f} us/alloc)", allocMs, allocMs * 1000.0 / N);
		OP_LOG_INFO("  Free:  {:.3f} ms ({:.1f} ns/free)", freeMs, freeMs * 1e6 / N);

#if OP_RENDERER_ENABLE_METRICS
		auto m = allocator.metrics();
		OP_LOG_INFO("  Pages: {}", m.pools.empty() ? 0 : m.pools[0].pageCount);
		OP_LOG_INFO("  Capacity: {:.1f} MB", m.capacityBytes / (1024.0 * 1024.0));
		OP_LOG_INFO("  Utilization: {:.1f}%", m.utilization * 100.0f);
#endif
	}



	std::exit(0);
}

void setup_scene(entt::registry& registry)
{
	auto primaryWindow =
		registry.view<engine::PrimaryWindow>().front();

	entt::entity viewGroup = registry.create();
	registry.emplace<engine::ViewGroup>(viewGroup);

	entt::entity camera = registry.create();
	registry.emplace<engine::SyncTo<engine::Render>>(camera);
	registry.emplace<engine::ActiveCamera>(camera);
	registry.emplace<engine::Camera>(camera);
	registry.emplace<engine::PerspectiveProjection>(camera);
	registry.emplace<engine::OrbitCameraControl>(camera,
		engine::OrbitCameraControl{
			.target = glm::dvec3(-4126144.27, -3890641.58, -2901040.69),
			.up = glm::normalize(glm::dvec3(-4126144.27, -3890641.58, -2901040.69)),
			.distance = 470.77,
			.yaw = -2.8500,
			.pitch = -0.1433
		});
	registry.emplace<engine::Relation<engine::RendersTo>>(
		camera, primaryWindow);
	registry.emplace<engine::Relation<engine::InViewGroup>>(camera, viewGroup);

	//// Listen for tileset root load to center camera.
	//auto& dispatcher = registry.ctx().get<entt::dispatcher>();
	//dispatcher.sink<tiles3d::Tileset3dLoadEvent>()
	//	.connect<&on_tileset_loaded>(registry);

	// Test tileset.
	auto& tilesetContext =
		registry.ctx().get<tiles3d::TilesetContext>();
	entt::entity tileset = registry.create();
	registry.emplace<engine::Transform>(tileset);
	registry.emplace<tiles3d::Tileset3dDesc>(tileset, tiles3d::Tileset3dDesc{
		.ion = tiles3d::IonSource{
			//.assetId = 4513411, // ljubljana
			.assetId = 4513857, // stadium
			.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2UzMzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9.4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA"
			
			//.assetId = 4513987,
			//.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI4MjRiOWIyMS02NTkyLTRjMjgtOTg2ZC05NjBjY2E1NTQ3YzAiLCJpZCI6NDAwNjcxLCJpYXQiOjE3NzMwNDY2Njh9.cNpvKhQSWbGEM555n-a6FaEojSY-WNaZUFPKf9RIiFs"
			}
		});
}

} // anonymous namespace

namespace app
{

App::App(Settings settings)
	: settings_(settings)
{
	init();
}

void App::run()
{
	using namespace engine;

	Engine engine;

	engine.addPlugin(TimePlugin{});
	engine.addPlugin(ThreadPoolPlugin{});
	engine.addPlugin(GlfwPlugin{});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(WindowPlugin{ .primaryWindowDesc = { .width = 1920, .height = 1080 } });
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
	//engine.addPlugin(PipelinedPlugin<Render>{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(OrbitCameraControlPlugin{});
	engine.addPlugin(RenderGraphPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(tiles3d::Tiles3dPlugin{});

	engine.addSystem<Main, Startup, &setup_scene>();
	engine.addSystem<Main, Update, &print_frame_time>();
	//engine.addSystem<Render, Startup, &benchmark_suballocator>();

	// Synthetic point cloud for CLOD visualization.
	//engine.addSystem<Render, Startup, &init_synthetic_point_cloud>();
	//engine.addSystem<Render, Extract, &extract_synthetic_point_cloud>();

	engine.run();
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
