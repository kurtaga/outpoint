#include "app/App.hpp"

#include "core/Log.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/TimePlugin.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/GlfwPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/GpuMetricsPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/Relation.hpp"

#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace app
{

using namespace engine;

App::App(Settings settings)
	: settings_(std::move(settings))
{
	init();
}


namespace // anonymous
{

// A solid cube of points spanning [-1, 1], colored by position (xyz -> rgb).
Points cube_points()
{
	constexpr int N = 20;

	Points points;
	points.data.reserve(N * N * N);

	for (int x = 0; x < N; ++x)
	for (int y = 0; y < N; ++y)
	for (int z = 0; z < N; ++z)
	{
		const glm::vec3 position{
			(x / float(N - 1) - 0.5f) * 2.0f,
			(y / float(N - 1) - 0.5f) * 2.0f,
			(z / float(N - 1) - 0.5f) * 2.0f,
		};

		const uint32_t r = static_cast<uint32_t>(x * 255 / (N - 1));
		const uint32_t g = static_cast<uint32_t>(y * 255 / (N - 1));
		const uint32_t b = static_cast<uint32_t>(z * 255 / (N - 1));
		const uint32_t rgba8 = r | (g << 8) | (b << 16) | (0xFFu << 24);

		points.data.push_back(Point{ position, rgba8 });
	}

	return points;
}

void setup_scene(entt::registry& registry)
{
	// WindowPlugin already spawned the primary window; use it for the main view.
	const entt::entity window = registry.view<PrimaryWindow>().front();

	// // Camera 5 units back on +Z, looking down -Z at the origin.
	const entt::entity camera = registry.create();
	registry.emplace<Camera>(camera);
	registry.emplace<ActiveCamera>(camera);
	registry.emplace<PerspectiveProjection>(camera);
	registry.emplace<Transform>(camera,
		Transform{ glm::translate(glm::dmat4(1.0), glm::dvec3(0.0, 0.0, 5.0)) });
	registry.emplace<Relation<RendersTo>>(camera, window);

	// Second window, viewing the same cloud from an angle.
	const entt::entity window2 = registry.create();
	registry.emplace<WindowDesc>(window2);

	const entt::entity camera2 = registry.create();
	registry.emplace<Camera>(camera2);
	registry.emplace<ActiveCamera>(camera2);
	registry.emplace<PerspectiveProjection>(camera2);
	registry.emplace<Transform>(camera2, Transform{
		glm::inverse(glm::lookAt(
			glm::dvec3(2.5, 1.5, 3.5),
			glm::dvec3(0.0),
			glm::dvec3(0.0, 1.0, 0.0))) });
	registry.emplace<Relation<RendersTo>>(camera2, window2);

	// A point cloud at the origin, shown by both cameras.
	const entt::entity cloud = registry.create();
	registry.emplace<PointCloud>(cloud);
	registry.emplace<Points>(cloud, cube_points());
	registry.emplace<Transform>(cloud);
}

} // anonymous namespace

void App::run()
{
	Engine engine;

	engine.addPlugin(MainPlugin{});
	engine.addPlugin(TimePlugin{});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(GlfwPlugin{});
	engine.addPlugin(WindowPlugin{});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
	engine.addPlugin(GpuMetricsPlugin{});
	engine.addPlugin(ExtractPlugin{});
	engine.addPlugin(SurfacePlugin{});
	engine.addPlugin(ViewPlugin{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(ObjectPlugin{});
	engine.addPlugin(PointCloudPlugin{});

	engine.addSystem<Main, Startup>(setup_scene);

	engine.run();
}

void App::init()
{
	OP_LOG_INFO("{} v{}", settings_.appName,
		std::string(settings_.appVersion));
}

} // namespace app
