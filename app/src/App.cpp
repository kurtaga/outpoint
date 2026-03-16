#include "app/App.hpp"

#include <iostream>
#include <memory>
#include <thread>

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
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/OrbitCameraPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"

#ifndef OUTPOINT_WEB
#include "engine/PipelinedPlugin.hpp"
// #include "tiles3d/Tiles3dPlugin.hpp"
#endif

#ifdef OUTPOINT_WEB
#include <emscripten/emscripten.h>
#endif

namespace
{

//#ifdef OUTPOINT_WEB
renderer::Buffer g_demoPointBuffer;
bool g_demoBufferReady = false;

void create_demo_points(entt::registry& render)
{
	if (g_demoBufferReady) return;

	auto* device = render.ctx().find<renderer::Device>();
	if (!device) return;

	constexpr uint32_t N = 100;
	constexpr uint32_t count = N * N * N;
	std::vector<engine::Point> points;
	points.reserve(count);

	for (uint32_t x = 0; x < N; x++)
	{
		for (uint32_t y = 0; y < N; y++)
		{
			for (uint32_t z = 0; z < N; z++)
			{
				float fx = (float(x) / N - 0.5f) * 100.0f;
				float fy = (float(y) / N - 0.5f) * 100.0f;
				float fz = (float(z) / N - 0.5f) * 100.0f;

				uint8_t r = uint8_t(x * 255 / N);
				uint8_t g = uint8_t(y * 255 / N);
				uint8_t b = uint8_t(z * 255 / N);
				uint32_t rgba = r | (g << 8) | (b << 16) | (255u << 24);

				points.push_back(engine::Point{
					.position = { fx, fy, fz },
					.rgba8 = rgba
				});
			}
		}
	}

	g_demoPointBuffer = device->createBuffer(renderer::BufferDesc{
		.size = count * sizeof(engine::Point),
		.usage = renderer::BufferUsage::Vertex,
		.label = "demo_points"
	});

	device->writeBuffer(g_demoPointBuffer, 0,
		std::as_bytes(std::span{ points }));

	g_demoBufferReady = true;

	std::cout << "Created demo point cloud: " << count << " points" << std::endl;
}

void extract_demo_points(entt::registry& render)
{
	if (!g_demoBufferReady) return;

	constexpr uint32_t count = 100 * 100 * 100;

	auto cameras = render.view<engine::View,
		engine::Relation<engine::RendersTo>>();

	for (auto [camEntity, view, rendersTo] : cameras.each())
	{
		auto entity = render.create();
		render.emplace<engine::Temporary>(entity);
		render.emplace<engine::ExtractedPointCloud>(entity,
			engine::ExtractedPointCloud{
				.points = renderer::BufferSpan{
					.buffer = &g_demoPointBuffer,
					.offsetBytes = 0,
					.sizeBytes = count * sizeof(engine::Point)
				},
				.count = count,
				.pointSpacingMeters = 1.0f,
				.localToWorldMatrix = glm::dmat4{ 1.0 }
			});

		auto& visible = render.get_or_emplace<
			engine::RenderVisibleEntities>(camEntity);
		visible.entities[engine::PointCloudClass]
			.push_back(entity);
	}
}
//#endif

// #ifndef OUTPOINT_WEB
// void on_tileset_loaded(entt::registry& registry,
// 	const tiles3d::Tileset3dLoadEvent& event)
// {
// 	for (auto [entity, orbit] :
// 		registry.view<engine::OrbitCameraControl>().each())
// 	{
// 		// Camera orbits around tileset center in ECEF.
// 		// Camera-relative rendering in Prepare handles precision.
// 		orbit.target = event.center;
// 	}
// }
// #endif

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
	registry.emplace<engine::OrbitCameraControl>(camera);
	registry.emplace<engine::Relation<engine::RendersTo>>(
		camera, primaryWindow);
	registry.emplace<engine::Relation<engine::InViewGroup>>(camera, viewGroup);

#ifndef OUTPOINT_WEB
	// Listen for tileset root load to center camera.
	auto& dispatcher = registry.ctx().get<entt::dispatcher>();
	// dispatcher.sink<tiles3d::Tileset3dLoadEvent>()
	// 	.connect<&on_tileset_loaded>(registry);

	// Test tileset.
	// auto& tilesetContext =
	// 	registry.ctx().get<tiles3d::TilesetContext>();
	// entt::entity tileset = registry.create();
	// registry.emplace<engine::Transform>(tileset);
	// registry.emplace<tiles3d::Tileset3dDesc>(tileset, tiles3d::Tileset3dDesc{
	// 	.ion = tiles3d::IonSource{
	// 		.assetId = 4513987,
	// 		.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI4MjRiOWIyMS02NTkyLTRjMjgtOTg2ZC05NjBjY2E1NTQ3YzAiLCJpZCI6NDAwNjcxLCJpYXQiOjE3NzMwNDY2Njh9.cNpvKhQSWbGEM555n-a6FaEojSY-WNaZUFPKf9RIiFs"
	// 	} });

	// // Second window.
	entt::entity window2 = registry.create();
	registry.emplace<engine::WindowDesc>(window2, engine::WindowDesc{
		.width = 800, .height = 600, .title = "Second Window"
	});

	entt::entity viewGroup2 = registry.create();
	registry.emplace<engine::ViewGroup>(viewGroup2);

	entt::entity camera2 = registry.create();
	registry.emplace<engine::SyncTo<engine::Render>>(camera2);
	registry.emplace<engine::ActiveCamera>(camera2);
	registry.emplace<engine::Camera>(camera2);
	registry.emplace<engine::PerspectiveProjection>(camera2);
	registry.emplace<engine::OrbitCameraControl>(camera2);
	registry.emplace<engine::Relation<engine::RendersTo>>(
		camera2, window2);
	registry.emplace<engine::Relation<engine::InViewGroup>>(camera2, viewGroup2);
#endif
}

#ifdef OUTPOINT_WEB
std::unique_ptr<engine::Engine> g_engine;

void main_loop()
{
	try
	{
		g_engine->tick();
	}
	catch (const std::exception& e)
	{
		std::cerr << "tick() exception: " << e.what() << std::endl;
		emscripten_cancel_main_loop();
	}
}
#endif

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

#ifdef OUTPOINT_WEB
	g_engine = std::make_unique<Engine>();
	auto& engine = *g_engine;
#else
	Engine engine;
#endif

	engine.addPlugin(TimePlugin{});
#ifndef OUTPOINT_WEB
	engine.addPlugin(ThreadPoolPlugin{});
#endif
	engine.addPlugin(GlfwPlugin{});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(WindowPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
#ifndef OUTPOINT_WEB
	engine.addPlugin(PipelinedPlugin<Render>{});
#endif
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(OrbitCameraControlPlugin{});
	engine.addPlugin(RenderGraphPlugin{});
	engine.addPlugin(PointCloudPlugin{});
#ifndef OUTPOINT_WEB
	// engine.addPlugin(tiles3d::Tiles3dPlugin{});
#endif

	engine.addSystem<Main, Startup, &setup_scene>();

	engine.addSystem<Render, Prepare, &create_demo_points>();
	engine.addSystem<Render, Extract, &extract_demo_points>();
#ifdef OUTPOINT_WEB

	engine.start();
	emscripten_set_main_loop(main_loop, 0, true);
#else
	engine.run();
#endif
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
