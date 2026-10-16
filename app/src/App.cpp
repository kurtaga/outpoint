#include "app/App.hpp"

#include "engine/DepthPickingPlugin.hpp"
#include "engine/FlyCameraController.hpp"
#include "engine/RenderFramePlugin.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif // __EMSCRIPTEN__

#include "core/Log.hpp"
#include "core/Assert.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/FramePlugin.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/PlatformPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "math/Ellipsoid.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/PickingPlugin.hpp"
#include "engine/ReadbackPlugin.hpp"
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

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <entt/entt.hpp>

#include "engine/CameraControllerPlugin.hpp"
#include "engine/GlobeCameraController.hpp"

#include <math.h>

#include "engine/RadixSort.hpp"
#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/ShaderSource.hpp"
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
		const std::uint32_t packedColor = r | (g << 8) | (b << 16) | (0xFFu << 24);

		points.data.push_back(PointGpu{ position, packedColor });
	}

	return points;
}

Points sphere_points()
{
	constexpr int samples = 50;

	Points points;
	points.data.reserve(samples * samples);

	for (int x = 0; x < samples; ++x)
	{
		for (int y = 0; y < samples; ++y)
		{
			double azimuth = static_cast<double>(x)/samples * 2 * M_PI;
			double zenith = static_cast<double>(y)/samples * 2 * M_PI;
			double px = cos(azimuth) * cos(zenith);
			double py = sin(zenith);
			double pz = sin(azimuth) * cos(zenith);
			glm::vec3 position = glm::vec3(px, py, pz);
			math::Color color = math::Color::fromRgb(255, 0, 0);

			points.data.push_back(PointGpu{ position, color.pack()});
		}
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
	const tiles3d::RootTileLoadedEvent& event)
{
	// The root tile's volume, already world space (ECEF), so it is used as is.
	const math::Obb<double>& bounds = event.obb;

	const glm::dvec3 center = bounds.center;
	const double radius = bounds.circumradius();

	for (auto [camera, projection, globe, frames] :
		registry.view<ActiveCamera, PerspectiveProjection,
			GlobeCameraController, FramesTileset>().each())
	{
		if (frames.tileset != event.tileset)
		{
			continue; // this camera frames a different tileset
		}

		// Back off far enough to fit the bounding sphere, with a little margin.
		const double range = 0.5 * radius /
			glm::sin(0.5 * static_cast<double>(projection.verticalFov));

		registry.replace<LocalTransform>(camera,
			globe_look_at(globe.ellipsoid, center, range,
				0.0,                      // heading: north
				glm::half_pi<double>())); // elevation: straight down (nadir)

		// Reverse-Z with an infinite far plane: keep the near plane small so
		// flying close to the cloud doesn't clip it.
		// projection.nearPlane = 1.0f;
	}
}

void setup_scene(entt::registry& registry)
{
	// WindowPlugin already spawned the primary window; use it for the main view.
	const entt::entity window = registry.view<PrimaryWindow>().front();
	registry.emplace<ui::UiSettings>(window,
		ui::UiSettings{
		// .defaultLayoutUri = "app://ui/default_layout.ini"
	});
	registry.emplace<ui::MenuBar>(window);
	registry.emplace<ui::DockSpace>(window);

	// Frame the cameras on the tileset once its bounds are published.
	registry.ctx().get<entt::dispatcher>()
		.sink<tiles3d::RootTileLoadedEvent>()
		.connect<&frame_camera_on_tileset>(registry);

	auto cameraGroup = registry.create();
	registry.emplace<VisibilityGroup>(cameraGroup);

	const entt::entity camera = registry.create();
	registry.emplace<Relation<InVisibilityGroup>>(camera, cameraGroup);
	registry.emplace<Camera>(camera,
		Camera{ .clearColor = math::Color::fromHex(0x111113) }); // UI LIGHT_BLACK
	registry.emplace<ActiveCamera>(camera);
	registry.emplace<PerspectiveProjection>(camera);
	// Default identity would put the camera at the ellipsoid centre, i.e.
	// inside the planet, where every pick ray exits on the far side.
	registry.emplace<LocalTransform>(camera,
		globe_look_at(math::Ellipsoid::WGS84,
			glm::dvec3{ math::Ellipsoid::WGS84.semiAxes.x, 0.0, 0.0 },
			math::Ellipsoid::WGS84.semiAxes.x * 2.0, // whole-globe view
			0.0,                                     // heading: north
			glm::half_pi<double>()));                // elevation: nadir
	registry.emplace<Relation<RendersTo>>(camera, window);
	registry.emplace<ui::Viewer>(camera, ui::Viewer{ .title = "Camera 1" });
	// registry.emplace<Composite>(camera, math::Rectangle<float>{
		// 0.0f, 0.0f, 0.5f, 1.0f});
	registry.emplace<GlobeCameraController>(camera);
	// registry.emplace<PickDepthSettings>(camera);
	// registry.emplace<EdlSettings>(camera);
	// Disk splats, interpolated (blended into a smooth surface).
	registry.emplace<PointCloudSettings>(camera,
		PointCloudSettings{
			.kernel = {
				.shape = PointKernelShape::Square
			},
			.interpolation = SurfaceInterpolation{}
		});
	registry.emplace<GaussianSplatSettings>(camera);

	Points points = sphere_points();

	auto pcEntity = registry.create();
	registry.emplace<PointCloud>(pcEntity, points.data.size());
	registry.emplace<Points>(pcEntity, points);
	registry.emplace<engine::LocalTransform>(pcEntity);
	// registry.emplace<HasCustomVisibilityCheck>(pcEntity);
	registry.emplace_or_replace<VisibilityClass>(pcEntity,
	VisibilityClass{ entt::type_hash<PointCloud>::value() });
	registry.emplace_or_replace<Object>(pcEntity);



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

	// const entt::entity camera2 = registry.create();
	// registry.emplace<Camera>(camera2,
	// 	Camera{ .clearColor = math::Color::fromHex(0x111113) }); // UI LIGHT_BLACK
	// registry.emplace<ActiveCamera>(camera2);
	// registry.emplace<PerspectiveProjection>(camera2);
	// registry.emplace<LocalTransform>(camera2);
	// registry.emplace<Relation<RendersTo>>(camera2, window);
	// registry.emplace<ui::Viewer>(camera2, ui::Viewer{ .title = "Camera 1" });
	// // registry.emplace<Composite>(camera2, math::Rectangle<float>{
	// 	// 0.5f, 0.0f, 0.5f, 1.0f});
	// registry.emplace<GlobeCameraController>(camera2);
	// // Disk splats, simple pass.
	// registry.emplace<EdlSettings>(camera2);
	// // Disk splats, interpolated (blended into a smooth surface).
	// registry.emplace<PointCloudSettings>(camera2,
	// 	PointCloudSettings{
	// 		.kernel = {
	// 			.shape = PointKernelShape::Square
	// 		},
	// 		.interpolation = SurfaceInterpolation{}
	// 	});
	// registry.emplace<GaussianSplatSettings>(camera2);
	//
	// // Each active camera observes through its own visibility group, so cesium
	// // selects and culls per camera instead of unioning all cameras into one.
	// const entt::entity group2 = registry.create();
	// registry.emplace<VisibilityGroup>(group2);
	// registry.emplace<Relation<InVisibilityGroup>>(camera2, group2);
	//
	//
	// // A camera to look at rather than through. No ActiveCamera, so extract_cameras
	// // skips it: no View, no render targets, and cesium never sees it as a view
	// // state. Child of camera2 so it rides along, sitting ahead of it and yawed
	// // across, which puts its frustum side on in camera2's view. Select it in
	// // Entities to see the wireframe.
	// const entt::entity camera3 = registry.create();
	// registry.emplace<Camera>(camera3,
	// 	Camera{ .clearColor = math::Color::fromHex(0x111113) }); // UI LIGHT_BLACK
	// registry.emplace<ActiveCamera>(camera3);
	// registry.emplace<PerspectiveProjection>(camera3);
	// registry.emplace<LocalTransform>(camera3);
	// registry.emplace<Relation<RendersTo>>(camera3, window);
	// registry.emplace<ui::Viewer>(camera3, ui::Viewer{ .title = "Camera 2" });
	// registry.emplace<GlobeCameraController>(camera3);
	// registry.emplace<EdlSettings>(camera3);
	// registry.emplace<PointCloudSettings>(camera3,
	// 	PointCloudSettings{
	// 		.kernel = {
	// 			.shape = PointKernelShape::Square
	// 		},
	// 		.interpolation = SurfaceInterpolation{}
	// 	});
	//
	// const entt::entity group3 = registry.create();
	// registry.emplace<VisibilityGroup>(group3);
	// registry.emplace<Relation<InVisibilityGroup>>(camera3, group3);

	// The globe as an entity: one authoritative ellipsoid that picking
	// intersects and anything else needing the planet's shape can read.
	const entt::entity globe = registry.create();
	registry.emplace<math::Ellipsoid>(globe, math::Ellipsoid::WGS84);

	const entt::entity tileset = registry.create();
	registry.emplace<LocalTransform>(tileset);
	registry.emplace<tiles3d::Tileset>(tileset, tiles3d::Tileset{
		.source = tiles3d::CesiumIon{
			// .assetId = 4513857, // stadium
			// .accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2UzMzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9.4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA",
			// .assetId = 4547222, // public
			.assetId = 4770876, // splat bridge
			.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI4MjRiOWIyMS02NTkyLTRjMjgtOTg2ZC05NjBjY2E1NTQ3YzAiLCJpZCI6NDAwNjcxLCJpYXQiOjE3NzMwNDY2Njh9.cNpvKhQSWbGEM555n-a6FaEojSY-WNaZUFPKf9RIiFs"
		},
		// Aggressive refinement — load much finer detail (more points).
		.maximumScreenSpaceError = 8.0,
	});

	// registry.emplace<FramesTileset>(camera, FramesTileset{ tileset });

	const entt::entity tileset2 = registry.create();
	// TEMP: offset to see what a non-identity tileset transform breaks. Geometry
	// moves, but the bounds and cesium's LOD/culling are all still in the
	// tileset's own ECEF space, so they stay behind.
	registry.emplace<LocalTransform>(tileset2);
	// registry.emplace<LocalTransform>(tileset2,
	// 	LocalTransform{ glm::translate(glm::dmat4{ 1.0 },
	// 		glm::dvec3{ 1000.0, 0.0, 0.0 }) });
	// registry.emplace<tiles3d::Tileset>(tileset2, tiles3d::Tileset{
	// 	.ion = tiles3d::CesiumIon{
	// 		.assetId = 4513857, // stadium (point cloud)
	// 		.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2UzMzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9.4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA",
	// 	},
	// 	// Aggressive refinement — load much finer detail (more points).
	// 	.maximumScreenSpaceError = 8.0,
	// });
//
#if not defined(__EMSCRIPTEN__)
	registry.emplace<tiles3d::Tileset>(tileset2,
	  tiles3d::Tileset{
		.source = std::string{"/home/kurta/tilesets/ljubljana/tileset.json"},
	});
// #else // !__EMSCRIPTEN__
// 	registry.emplace<tiles3d::Tileset>(tileset2,
// 	  tiles3d::Tileset{
// 		.source = std::string{"https://data.kurta.dev/ljubljana/tileset.json"},
// 	});
#endif
// 	// Each camera frames its own tileset: primary → splats, the other two →
	// points, so one can be orbited away to look at the other's frustum.
	registry.emplace<FramesTileset>(camera, FramesTileset{ tileset2 });
	// registry.emplace<FramesTileset>(camera2, FramesTileset{ tileset2 });
	// registry.emplace<FramesTileset>(camera3, FramesTileset{ tileset2 });

	// Second window: raw compositing, no UI. Two cameras stacked top/bottom via
	// Composite viewports, so the CompositePlugin input-focus path
	// (resolve_input_focus) can be tested — only the half under the cursor
	// should drive its camera.
	// const entt::entity splitWindow = registry.create();
	// registry.emplace<WindowDescriptor>(splitWindow, WindowDescriptor{
	// 	.width = 1280,
	// 	.height = 800,
	// 	.title = "Outpoint Splitscreen",
	// 	.clearColor = math::Color::fromHex(0x0A0A0B),
	// });
	//
	// const auto make_split_camera = [&](const math::Rectangle<float>& viewport,
	// 	entt::entity framedTileset)
	// {
	// 	const entt::entity camera = registry.create();
	// 	registry.emplace<Camera>(camera,
	// 		Camera{ .clearColor = math::Color::fromHex(0x111113) });
	// 	registry.emplace<ActiveCamera>(camera);
	// 	registry.emplace<PerspectiveProjection>(camera);
	// 	registry.emplace<LocalTransform>(camera);
	// 	registry.emplace<Relation<RendersTo>>(camera, splitWindow);
	// 	registry.emplace<Composite>(camera,
	// 		Composite{ .normalizedViewport = viewport });
	// 	registry.emplace<GlobeCameraController>(camera);
	// 	registry.emplace<EdlSettings>(camera);
	// 	registry.emplace<PointCloudSettings>(camera, PointCloudSettings{
	// 		.kernel = { .shape = PointKernelShape::Square },
	// 		.interpolation = SurfaceInterpolation{} });
	// 	registry.emplace<GaussianSplatSettings>(camera);
	// 	registry.emplace<FramesTileset>(camera, FramesTileset{ framedTileset });
	// };
	//
	// // Top half frames the splats, bottom half the points.
	// make_split_camera(math::Rectangle<float>{ 0.0f, 0.0f, 1.0f, 0.5f }, tileset);
	// make_split_camera(math::Rectangle<float>{ 0.0f, 0.5f, 1.0f, 0.5f }, tileset2);
}

} // anonymous namespace

void App::run()
{
#ifdef __EMSCRIPTEN__
	// Heap-allocated so it outlives run(): on the web engine.run() hands the
	// frame loop to the browser and unwinds this stack frame, so a stack-local
	// Engine would be destroyed mid-loop. Process-lifetime; not deleted.
	Engine& engine = *new Engine{};
#else // !__EMSCRIPTEN__
	Engine engine;
#endif // __EMSCRIPTEN__

	engine.addPlugin(MainPlugin{});
	engine.addPlugin(ThreadPoolPlugin{ 4 });
	engine.addPlugin(FramePlugin{});
	engine.addPlugin(FileSystemPlugin{
		{
			std::pair{"app", OP_APP_ASSETS_DIRECTORY}
		}});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(PlatformPlugin{});
#ifdef __EMSCRIPTEN__
	// Size the window to the browser viewport so the canvas fills the page,
	// and GLFW/the surface use matching dimensions (so input maps correctly).
	const std::uint32_t windowWidth =
		static_cast<std::uint32_t>(emscripten_run_script_int("window.innerWidth"));
	const std::uint32_t windowHeight =
		static_cast<std::uint32_t>(emscripten_run_script_int("window.innerHeight"));
#else // !__EMSCRIPTEN__
	const std::uint32_t windowWidth = 1600;
	const std::uint32_t windowHeight = 800;
#endif // __EMSCRIPTEN__

	engine.addPlugin(WindowPlugin{
		.primaryWindowDescriptor = WindowDescriptor{
			.width = windowWidth,
			.height = windowHeight,
			.title = "Outpoint",
			.clearColor = math::Color::fromHex(0x0A0A0B) // ui dark black
		},
		.engineExitPolicy = EngineExitPolicy::AllWindowsClosed
	});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{}); // adds ExtractPlugin
	engine.addPlugin(RenderFramePlugin{});
	engine.addPlugin(SurfacePlugin{});
	engine.addPlugin(ViewPlugin{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(CompositePlugin{});
	engine.addPlugin(CameraControllerPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(PickingPlugin{});
	engine.addPlugin(ReadbackPlugin{});
	engine.addPlugin(DepthPickingPlugin{});
	engine.addPlugin(ObjectPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(GaussianSplatPlugin{});
	engine.addPlugin(EdlPlugin{});
	engine.addPlugin(tiles3d::TilesPlugin{});
	engine.addPlugin(ui::UiPlugin{});
	engine.addPlugin(ui::DockingPlugin{});
	engine.addPlugin(ui::ViewerPlugin{});

	// Compose this app's UI features: a floating menu bar and a docked
	// Outliner panel. (Camera viewers are handled by ViewerPlugin via the
	// Viewer component on each camera.)
	ui::widget::build<ui::MenuBar>(engine);

	OP_ADD_SYSTEM(Main, Startup, setup_scene);

	engine.run();
}

void App::init()
{
	OP_LOG_INFO("{} v{}", settings_.appName,
		std::string(settings_.appVersion));
}

} // namespace app