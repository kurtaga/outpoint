#include "app/App.hpp"

#include "core/Log.hpp"
#include "core/Assert.hpp"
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
#include "engine/RadixSort.hpp"
#include "engine/BlitPlugin.hpp"
#include "engine/EdlPlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/Relation.hpp"
#include "tiles3d/Tiles3dPlugin.hpp"
#include "tiles3d/Tileset.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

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
[[maybe_unused]] Points cube_points()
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

// Stupid loader for the antimatter15 ".splat" format: 32 bytes per splat, already
// activated (linear scale, RGBA8 color, sigmoid opacity, byte-packed quaternion),
// which is exactly our Gaussian convention. Demo-only.
Gaussians load_splat(const std::filesystem::path& path)
{
	std::ifstream file{ path, std::ios::binary };
	OP_CHECK(file && "failed to open splat file");

	constexpr std::size_t STRIDE = 32;
	Gaussians gaussians;

	std::array<std::byte, STRIDE> raw;
	while (file.read(reinterpret_cast<char*>(raw.data()), STRIDE))
	{
		float position[3];
		float scale[3];
		std::memcpy(position, raw.data() + 0, sizeof(position));
		std::memcpy(scale, raw.data() + 12, sizeof(scale));
		const auto* color = reinterpret_cast<const uint8_t*>(raw.data() + 24);
		const auto* rotation = reinterpret_cast<const uint8_t*>(raw.data() + 28);

		// Bytes are (q * 128 + 128) of the normalized quaternion (w, x, y, z).
		const glm::quat quat = glm::normalize(glm::quat{
			(rotation[0] - 128.0f) / 128.0f,
			(rotation[1] - 128.0f) / 128.0f,
			(rotation[2] - 128.0f) / 128.0f,
			(rotation[3] - 128.0f) / 128.0f,
		});

		gaussians.data.push_back(GaussianGpu{
			.position = { position[0], position[1], position[2] },
			.scale = { scale[0], scale[1], scale[2] },
			.rotation = quat,
			.shDc = static_cast<uint32_t>(color[0]) |
				(static_cast<uint32_t>(color[1]) << 8) |
				(static_cast<uint32_t>(color[2]) << 16) |
				(0xFFu << 24),
			.opacity = color[3] / 255.0f,
		});
	}

	OP_LOG_INFO("loaded {} splats from {}",
		gaussians.data.size(), path.string());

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

	// Load a real gaussian splat scene. 3DGS data is Y-down and arbitrarily
	// centered, so recenter to the origin and flip upright; the cameras below
	// then simply look at the origin.
	Gaussians splats = load_splat("assets/splats/train.splat");

	const auto count =
		static_cast<double>(std::max<std::size_t>(splats.data.size(), 1));

	glm::dvec3 sum{ 0.0 };
	for (const GaussianGpu& g : splats.data)
	{
		sum += glm::dvec3(g.position);
	}
	const glm::dvec3 centroid = sum / count;

	double spread = 0.0;
	for (const GaussianGpu& g : splats.data)
	{
		const glm::dvec3 d = glm::dvec3(g.position) - centroid;
		spread += glm::dot(d, d);
	}
	// 2-sigma radius: robust to the stray floaters 3DGS scenes always have.
	const double radius = std::max(2.0 * std::sqrt(spread / count), 1.0);
	const double distance = radius * 0.1;

	const glm::dmat4 model =
		glm::rotate(glm::dmat4(1.0), glm::pi<double>(),
			glm::dvec3(0.02, 0.0, 0.0)) *
		glm::translate(glm::dmat4(1.0), -centroid);

	const entt::entity splatEntity = registry.create();
	registry.emplace<GaussianSplat>(splatEntity);
	registry.emplace<Gaussians>(splatEntity, std::move(splats));
	registry.emplace<Transform>(splatEntity, Transform{ model });

	const float nearPlane = static_cast<float>(std::max(radius * 0.01, 0.05));
	const float farPlane = static_cast<float>(distance + radius * 4.0);

	// Main view: straight back on +Z.
	const entt::entity camera = registry.create();
	registry.emplace<Camera>(camera);
	registry.emplace<ActiveCamera>(camera);
	auto& projection = registry.emplace<PerspectiveProjection>(camera);
	projection.nearPlane = nearPlane;
	projection.farPlane = farPlane;
	registry.emplace<Transform>(camera, Transform{
		glm::translate(glm::dmat4(0.25), glm::dvec3(0.0, 0.0, distance)) });
	registry.emplace<Relation<RendersTo>>(camera, window);

	// Second window/view from an angle — exercises multi-view.
	const entt::entity window2 = registry.create();
	registry.emplace<WindowDesc>(window2);

	const entt::entity camera2 = registry.create();
	registry.emplace<Camera>(camera2);
	registry.emplace<ActiveCamera>(camera2);
	auto& projection2 = registry.emplace<PerspectiveProjection>(camera2);
	projection2.nearPlane = nearPlane;
	projection2.farPlane = farPlane;
	const glm::dvec3 eye = glm::normalize(glm::dvec3(0.7, 0.4, 1.0)) * distance;
	registry.emplace<Transform>(camera2, Transform{
		glm::inverse(glm::lookAt(eye, glm::dvec3(0.0),
			glm::dvec3(0.0, 1.0, 0.0))) });
	registry.emplace<Relation<RendersTo>>(camera2, window2);

	// Tileset framing handler kept connected (unused without a TilesetSource).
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
	engine.addPlugin(RadixSortPlugin{});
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