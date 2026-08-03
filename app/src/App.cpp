#include "app/App.hpp"

#include "core/Log.hpp"
#include "core/Assert.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/TimePlugin.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/PlatformPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/GaussianSplatPlugin.hpp"
#include "engine/CompositePlugin.hpp"
#include "engine/EdlPlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/Relation.hpp"
#include "tiles3d/TilesPlugin.hpp"
#include "ui/UiPlugin.hpp"
#include "ui/DockingPlugin.hpp"
#include "ui/ViewerPlugin.hpp"
#include "ui/MenuBar.hpp"
#include "ui/Scene.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <entt/entt.hpp>

#include "engine/CameraControllerPlugin.hpp"
#include "engine/GlobeCameraController.hpp"

#include "engine/RadixSort.hpp"
#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ShaderLoader.hpp"
#include "graphics/WgpuInstance.hpp"

#include <array>
#include <numeric>
#include <span>
#include <vector>

#include "core/Hash.hpp"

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

		const std::uint32_t r = static_cast<std::uint32_t>(x * 255 / (N - 1));
		const std::uint32_t g = static_cast<std::uint32_t>(y * 255 / (N - 1));
		const std::uint32_t b = static_cast<std::uint32_t>(z * 255 / (N - 1));
		const std::uint32_t rgba = r | (g << 8) | (b << 16) | (0xFFu << 24);

		points.data.push_back(PointGpu{ position, rgba });
	}

	return points;
}

// Links a camera to the tileset it should frame.
struct FramesTileset
{
	entt::entity tileset = entt::null;
};

// Frame the camera(s) bound to a tileset once its bounds are published, so the
// controller centres on it (and pan works around it).
void frame_camera_on_tileset(entt::registry& registry,
	const tiles3d::TilesetLoadedEvent& event)
{
	const auto& bounds = registry.get<tiles3d::TilesetBounds>(event.entity);
	const auto& tilesetTransform = registry.get<GlobalTransform>(event.entity);

	// Bounds are in the tileset's own space; lift the centre to world.
	const glm::dvec3 center =
		glm::dvec3(tilesetTransform.matrix * glm::dvec4(bounds.center, 1.0));
	const double radius = bounds.radius;

	for (auto [camera, projection, globe, frames] :
		registry.view<ActiveCamera, PerspectiveProjection,
			GlobeCameraController, FramesTileset>().each())
	{
		if (frames.tileset != event.entity)
		{
			continue; // this camera frames a different tileset
		}

		globe.target = center;
		// Back off far enough to fit the bounding sphere, with a little margin.
		globe.distance = 1.3 * radius /
			glm::sin(0.5 * static_cast<double>(projection.verticalFov));
		globe.yawDeg = 0.0f;    // face north
		globe.pitchDeg = 90.0f; // straight-down (nadir) view

		// Reverse-Z with an infinite far plane: keep the near plane small so
		// flying close to the cloud doesn't clip it.
		projection.nearPlane = 1.0f;
	}
}

void setup_scene(entt::registry& registry)
{
	// WindowPlugin already spawned the primary window; use it for the main view.
	const entt::entity window = registry.view<PrimaryWindow>().front();
	registry.emplace<ui::UiSettings>(window);
	registry.emplace<ui::MenuBar>(window);
	registry.emplace<ui::Dockspace>(window);
	registry.emplace<ui::Scene>(window);
	
	// Frame the cameras on the tileset once its bounds are published.
	registry.ctx().get<entt::dispatcher>()
		.sink<tiles3d::TilesetLoadedEvent>()
		.connect<&frame_camera_on_tileset>(registry);

	const entt::entity camera = registry.create();
	registry.emplace<Camera>(camera,
		Camera{ .clearColor = math::Color::fromHex(0x111113) }); // UI LIGHT_BLACK
	registry.emplace<ActiveCamera>(camera);
	registry.emplace<PerspectiveProjection>(camera);
	registry.emplace<LocalTransform>(camera);
	registry.emplace<Relation<RendersTo>>(camera, window);
	registry.emplace<ui::Viewer>(camera, ui::Viewer{ .title = "Camera 0" });
	// registry.emplace<Composite>(camera, math::Rectangle<float>{
		// 0.0f, 0.0f, 0.5f, 1.0f});
	registry.emplace<GlobeCameraController>(camera);
	registry.emplace<EdlSettings>(camera);
	// Disk splats, interpolated (blended into a smooth surface).
	registry.emplace<PointCloudSettings>(camera,
		PointCloudSettings{
			.kernel = {
				.shape = PointKernelShape::Square
			},
			.interpolation = SurfaceInterpolation{}
		});
	registry.emplace<GaussianSplatSettings>(camera);

	// const entt::entity window2 = registry.create();
	// registry.emplace<WindowDescriptor>(window2,
	// 	WindowDescriptor{ .title = "Outpoint Point Cloud" });
	// registry.emplace<UiSettings>(window2,
	// 	UiSettings{ .fontUri = "engine://fonts/Inter_18pt-Regular.ttf" });

	// UI chrome on the window: a top menu bar and a right-edge properties
	// sidebar. Panels are content widgets pushed into the sidebar (no floating
	// windows); the per-type systems are registered in App::run.
	// registry.emplace<MenuBar>(window2);
	// auto& sidebar = registry.emplace<Sidebar>(window2);
	// sidebar.widgets.push_back(
	// 	[](entt::registry& registry, entt::entity window)
	// 	{
	// 		PointCloudPanel{}.build(registry, window);
	// 	});

	const entt::entity camera2 = registry.create();
	registry.emplace<Camera>(camera2,
		Camera{ .clearColor = math::Color::fromHex(0x111113) }); // UI LIGHT_BLACK
	registry.emplace<ActiveCamera>(camera2);
	registry.emplace<PerspectiveProjection>(camera2);
	registry.emplace<LocalTransform>(camera2);
	registry.emplace<Relation<RendersTo>>(camera2, window);
	registry.emplace<ui::Viewer>(camera2, ui::Viewer{ .title = "Camera 1" });
	// registry.emplace<Composite>(camera2, math::Rectangle<float>{
		// 0.5f, 0.0f, 0.5f, 1.0f});
	registry.emplace<GlobeCameraController>(camera2);
	// Disk splats, simple pass.
	registry.emplace<EdlSettings>(camera2);
	// Disk splats, interpolated (blended into a smooth surface).
	registry.emplace<PointCloudSettings>(camera2,
		PointCloudSettings{
			.kernel = {
				.shape = PointKernelShape::Square
			},
			.interpolation = SurfaceInterpolation{}
		});

	const entt::entity tileset = registry.create();
	registry.emplace<LocalTransform>(tileset);
	registry.emplace<tiles3d::Tileset>(tileset, tiles3d::Tileset{
		.ion = tiles3d::CesiumIon{
			// .assetId = 4513857, // stadium
			// .accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2UzMzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9.4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA",
			.assetId = 4770876, // splat bridge
			.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI4MjRiOWIyMS02NTkyLTRjMjgtOTg2ZC05NjBjY2E1NTQ3YzAiLCJpZCI6NDAwNjcxLCJpYXQiOjE3NzMwNDY2Njh9.cNpvKhQSWbGEM555n-a6FaEojSY-WNaZUFPKf9RIiFs"
		},
		// Aggressive refinement — load much finer detail (more points).
		.maximumScreenSpaceError = 8.0,
	});

	const entt::entity tileset2 = registry.create();
	registry.emplace<LocalTransform>(tileset2);
	registry.emplace<tiles3d::Tileset>(tileset2, tiles3d::Tileset{
		.ion = tiles3d::CesiumIon{
			.assetId = 4513857, // stadium (point cloud)
			.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2UzMzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9.4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA",
		},
		// Aggressive refinement — load much finer detail (more points).
		.maximumScreenSpaceError = 8.0,
	});

	// Each camera frames its own tileset: primary → splats, secondary → points.
	registry.emplace<FramesTileset>(camera, FramesTileset{ tileset });
	registry.emplace<FramesTileset>(camera2, FramesTileset{ tileset2 });
}

} // anonymous namespace

void App::run()
{
	Engine engine;

	engine.addPlugin(MainPlugin{});
	engine.addPlugin(ThreadPoolPlugin{ 4 });
	engine.addPlugin(TimePlugin{});
	engine.addPlugin(FileSystemPlugin{
		{
			std::pair{"app", OP_APP_ASSETS_DIRECTORY}
		}});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(PlatformPlugin{});
	engine.addPlugin(WindowPlugin{
		.primaryWindowDescriptor = WindowDescriptor{
			.width = 1600,
			.height = 800,
			.title = "Outpoint Gaussian Splat",
			.clearColor = math::Color::fromHex(0x0A0A0B) // ui dark black
		},
		.engineExitPolicy = EngineExitPolicy::AllWindowsClosed
	});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
	engine.addPlugin(ExtractPlugin{});
	engine.addPlugin(SurfacePlugin{});
	engine.addPlugin(ViewPlugin{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(CompositePlugin{});
	engine.addPlugin(CameraControllerPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(ObjectPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(GaussianSplatPlugin{});
	engine.addPlugin(EdlPlugin{});
	engine.addPlugin(tiles3d::TilesPlugin{});
	engine.addPlugin(ui::UiPlugin{});
	engine.addPlugin(ui::DockingPlugin{});
	engine.addPlugin(ui::ViewerPlugin{});

	// Compose this app's UI features: a floating menu bar and a docked Scene
	// panel. (Camera viewers are handled by ViewerPlugin via the Viewer
	// component on each camera.)
	ui::window::build<ui::MenuBar>(engine);
	ui::window::build_docked<ui::Scene>(engine);

	OP_ADD_SYSTEM(Main, Startup, setup_scene);

	engine.run();
}

void App::init()
{
	OP_LOG_INFO("{} v{}", settings_.appName,
		std::string(settings_.appVersion));
}

} // namespace app