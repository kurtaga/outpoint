#include "app/App.hpp"

#include <iostream>
#include <thread>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <entt/entt.hpp>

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
#include "engine/ObjectPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/RenderGraphTargetsPlugin.hpp"
#include "engine/EdlPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/Type.hpp"

namespace
{

std::vector<engine::Point> make_grid_points()
{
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

	return points;
}

// Spawns a camera rendering to the given window, optionally with EDL.
// Each camera gets its own view group so the two views are independent.
entt::entity spawn_camera(entt::registry& registry, entt::entity window,
	bool edl)
{
	entt::entity viewGroup = registry.create();
	registry.emplace<engine::ViewGroup>(viewGroup);

	entt::entity camera = registry.create();
	registry.emplace<engine::SyncTo<engine::Render>>(camera);
	registry.emplace<engine::ActiveCamera>(camera);
	registry.emplace<engine::Camera>(camera);
	registry.emplace<engine::VisibleEntities>(camera);
	registry.emplace<engine::PerspectiveProjection>(camera);
	registry.emplace<engine::OrbitCameraControl>(camera);
	registry.emplace<engine::Relation<engine::RendersTo>>(camera, window);
	registry.emplace<engine::Relation<engine::InViewGroup>>(camera, viewGroup);

	if (edl)
	{
		registry.emplace<engine::Edl>(camera);
	}

	return camera;
}

void setup_scene(entt::registry& registry)
{
	auto primaryWindow =
		registry.view<engine::PrimaryWindow>().front();

	// Second window for side-by-side comparison: same scene, no EDL.
	entt::entity secondaryWindow = registry.create();
	registry.emplace<engine::WindowDesc>(secondaryWindow, engine::WindowDesc{
		.title = "Outpoint (no EDL)" });

	spawn_camera(registry, primaryWindow, /*edl=*/true);
	spawn_camera(registry, secondaryWindow, /*edl=*/false);

	// Manual point cloud: spawned in the main world. Extract hands the CPU
	// points to the render world; prepare uploads them to a GPU buffer.
	entt::entity cloud = registry.create();
	registry.emplace<engine::PointCloud>(cloud);
	registry.emplace<engine::Points>(cloud, make_grid_points());
	registry.emplace<engine::Transform>(cloud);
	registry.emplace<engine::Visibility>(cloud);
	registry.emplace<engine::VisibilityClass>(cloud,
		engine::VisibilityClass{ engine::type::id<engine::PointCloud>() });
	registry.emplace<engine::SyncTo<engine::Render>>(cloud);
	registry.emplace<engine::RenderLayers>(cloud, engine::RenderLayers{ 0 });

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
	engine.addPlugin(WindowPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
	engine.addPlugin(ObjectPlugin{});
	//engine.addPlugin(PipelinedPlugin<Render>{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(OrbitCameraControlPlugin{});
	engine.addPlugin(RenderGraphPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(EdlPlugin{});
	engine.addPlugin(RenderGraphTargetsPlugin{});

	engine.addSystem<Main, Startup, &setup_scene>();

	engine.run();
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: "
		<< std::string(settings_.appVersion) << std::endl;
}

} // namespace app
