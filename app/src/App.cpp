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
#include "engine/GaussianSplatPlugin.hpp"
#include "engine/BlitPlugin.hpp"
#include "engine/EdlPlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/Relation.hpp"
#include "tiles3d/Tiles3dPlugin.hpp"
#include "tiles3d/Tileset.hpp"

#include <algorithm>
#include <cstdint>
#include <random>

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

// A row of opaque white gaussians along x, for exercising the preprocess pass.
Gaussians test_gaussians()
{
	Gaussians gaussians;

	for (int i = 0; i < 8; ++i)
	{
		const float t = i / 7.0f;

		gaussians.data.push_back(Gaussian{
			.position = glm::vec3((t - 0.5f) * 2.0f, 0.0f, 0.0f),
			.scale = glm::vec3(0.1f),
			.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f), // identity (w, x, y, z)
			.sh_dc = 0xFFFFFFFFu,
			.opacity = 1.0f,
		});
	}

	return gaussians;
}

// Points every active camera at a tileset once its root loads, backing off by
// the bounding radius so the whole thing is in frame.
void frame_camera(entt::registry& registry, const tiles3d::TilesetRootLoaded& event)
{
	const double radius = std::max(event.radius, 1.0);
	const double distance = radius * 2.5;

	const glm::dvec3 dir = glm::normalize(glm::dvec3(0.4, 0.5, 1.0));
	const glm::dvec3 eye = event.center + dir * distance;
	const glm::dmat4 world = glm::inverse(
		glm::lookAt(eye, event.center, glm::dvec3(0.0, 1.0, 0.0)));

	for (const entt::entity camera : registry.view<ActiveCamera>())
	{
		if (registry.all_of<Transform>(camera))
		{
			registry.patch<Transform>(camera,
				[&](Transform& transform) { transform.matrix = world; });
		}

		if (auto* projection = registry.try_get<PerspectiveProjection>(camera))
		{
			projection->nearPlane =
				static_cast<float>(std::max(radius * 0.01, 0.1));
			projection->farPlane =
				static_cast<float>(distance + radius * 4.0);
		}
	}

	OP_LOG_INFO("tiles3d: framed cameras on root (radius {})", radius);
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
	registry.emplace<Edl>(camera2, Edl{ .strength = 300.0f, .radiusPixels = 1.0f });


	// Ten point-cloud cubes scattered near the origin — exercises per-object
	// transforms (each cube gets its own ObjectIndex / dynamic-offset bind).
	std::mt19937 rng{ 1337 };
	std::uniform_real_distribution<double> place{ -3.0, 3.0 };
	for (int i = 0; i < 10; ++i)
	{
		const entt::entity cloud = registry.create();
		registry.emplace<PointCloud>(cloud);
		registry.emplace<Points>(cloud, cube_points());
		registry.emplace<Transform>(cloud, Transform{
			glm::translate(glm::dmat4(1.0),
				glm::dvec3(place(rng), place(rng), place(rng))) *
			glm::scale(glm::dmat4(1.0), glm::dvec3(0.4)) });
	}

	// A gaussian splat cloud (preprocess pass only, for now).
	const entt::entity splats = registry.create();
	registry.emplace<GaussianSplat>(splats);
	registry.emplace<Gaussians>(splats, test_gaussians());
	registry.emplace<Transform>(splats);

	// Stream a 3D Tileset from Cesium ion. Its tiles load as point-cloud
	// entities automatically; frame_camera reacts to the root-loaded event.
	registry.ctx().get<entt::dispatcher>()
		.sink<tiles3d::TilesetRootLoaded>().connect<&frame_camera>(registry);

	// const entt::entity tileset = registry.create();
	// registry.emplace<Transform>(tileset);
	// registry.emplace<tiles3d::TilesetSource>(tileset, tiles3d::TilesetSource{
	// 	.ion = tiles3d::IonSource{
	// 		.assetId = 4513987,
	// 		.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI4MjRiOWIyMS02NTkyLTRjMjgtOTg2ZC05NjBjY2E1NTQ3YzAiLCJpZCI6NDAwNjcxLCJpYXQiOjE3NzMwNDY2Njh9.cNpvKhQSWbGEM555n-a6FaEojSY-WNaZUFPKf9RIiFs",
	// 	},
	// });
}

} // anonymous namespace

void App::run()
{
	Engine engine;

	engine.addPlugin(MainPlugin{});
	engine.addPlugin(ThreadPoolPlugin{});
	engine.addPlugin(TimePlugin{});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(GlfwPlugin{});
	engine.addPlugin(WindowPlugin{});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
	// engine.addPlugin(GpuMetricsPlugin{});
	engine.addPlugin(ExtractPlugin{});
	engine.addPlugin(SurfacePlugin{});
	engine.addPlugin(ViewPlugin{});
	engine.addPlugin(BlitPlugin{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(ObjectPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(GaussianSplatPlugin{});
	engine.addPlugin(EdlPlugin{});
	engine.addPlugin(tiles3d::Tiles3dPlugin{});

	engine.addSystem<Main, Startup>(setup_scene);

	engine.run();
}

void App::init()
{
	OP_LOG_INFO("{} v{}", settings_.appName,
		std::string(settings_.appVersion));
}

} // namespace app