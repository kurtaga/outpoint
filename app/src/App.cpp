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
#include "engine/FileSystemPlugin.hpp"
#include "engine/Relation.hpp"

#include "ui/UiPlugin.hpp"
#include "ui/Widgets.hpp"
#include "ui/detail/IconsLucide.h"

#include "tiles3d/TilesPlugin.hpp"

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
		const uint32_t rgba = r | (g << 8) | (b << 16) | (0xFFu << 24);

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

	int index = 0;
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

		// Vary the angle per camera so split-screen views differ: first camera
		// is a straight-down nadir, subsequent ones are yawed and tilted.
		globe.yawDeg = index * 45.0f;
		globe.pitchDeg = 90.0f - index * 35.0f;

		// Reverse-Z with an infinite far plane: keep the near plane small so
		// flying close to the cloud doesn't clip it.
		projection.nearPlane = 1.0f;

		++index;
	}
}

// Tag placed on the tileset that pressing "0" snaps the camera to.
struct SplatJumpTarget
{
};

// Press "0" to snap the camera to frame the Gaussian-splat tileset. Holding it
// just keeps the camera parked there; release and orbit as usual. No-op until
// the tileset's bounds have loaded (TilesetBounds present).
void jump_to_splat(entt::registry& registry)
{
	if (!registry.ctx().get<KeyState>().isPressed(platform::Key::J))
	{
		return;
	}

	for (const entt::entity tileset :
		registry.view<SplatJumpTarget, tiles3d::TilesetBounds, GlobalTransform>())
	{
		const auto& bounds = registry.get<tiles3d::TilesetBounds>(tileset);
		const auto& transform = registry.get<GlobalTransform>(tileset);
		const glm::dvec3 center =
			glm::dvec3(transform.matrix * glm::dvec4(bounds.center, 1.0));

		for (auto [camera, projection, globe] :
			registry.view<ActiveCamera, PerspectiveProjection,
				GlobeCameraController>().each())
		{
			globe.target = center;
			globe.distance = 1.3 * bounds.radius /
				glm::sin(0.5 * static_cast<double>(projection.verticalFov));
			globe.yawDeg = 30.0f;
			globe.pitchDeg = 45.0f;
			projection.nearPlane = 1.0f;
		}
		break; // only one splat tileset
	}
}

// Point cloud settings panel. The panel being open means "render point clouds":
// closing it removes PointCloudSettings (see the panel's onClose), and
// extract::drop mirrors that removal to the render world. Kernel has no enable
// checkbox (the panel itself is the switch); Surface Interpolation is an optional
// sub-feature within the settings.
void draw_point_cloud_panel(entt::registry& registry, entt::entity camera)
{
	if (!registry.all_of<PointCloudSettings>(camera))
	{
		return; // being closed this frame; nothing to edit
	}
	PointCloudSettings& settings = registry.get<PointCloudSettings>(camera);

	static const char* const shapeItems[] = { "Square", "Disk" };

	ui::begin_section("Kernel");
	if (ui::begin_properties("pc_kernel"))
	{
		int shape = static_cast<int>(settings.kernel.shape);
		ui::property_combo("Shape", &shape, shapeItems, 2);
		settings.kernel.shape = static_cast<PointKernelShape>(shape);

		ui::property_slider("Size", &settings.kernel.size, 0.0f, 0.5f, "%.3f");
		ui::property_slider("Growth", &settings.kernel.distanceSizeGrowth,
			0.0f, 0.01f, "%.4f");
		ui::end_properties();
	}
	ui::end_section();

	// Interpolation keeps its own cache so its values survive being switched off.
	static SurfaceInterpolation interpolationCache{};
	if (settings.interpolation)
	{
		interpolationCache = *settings.interpolation;
	}
	bool surfaceEnabled = settings.interpolation.has_value();

	ui::begin_category("Surface Interpolation", &surfaceEnabled);
	if (ui::begin_properties("pc_interp"))
	{
		ui::property_slider("Depth", &interpolationCache.depthThreshold,
			0.0f, 0.01f, "%.4f");
		ui::property_slider("Falloff", &interpolationCache.falloff,
			0.0f, 20.0f, "%.1f");
		ui::end_properties();
	}
	ui::end_category();

	settings.interpolation = surfaceEnabled
		? std::optional<SurfaceInterpolation>(interpolationCache)
		: std::nullopt;
}

void setup_scene(entt::registry& registry)
{
	// WindowPlugin already spawned the primary window; use it for the main view.
	const entt::entity window = registry.view<PrimaryWindow>().front();

	// Primary window hosts the UI; window2 stays pure rendering (no marker).
	// Fonts come from the ui module's own assets (ui://), so nothing to set.
	registry.emplace<ui::UiSettings>(window);

	// Frame the cameras on the tileset once its bounds are published.
	registry.ctx().get<entt::dispatcher>()
		.sink<tiles3d::TilesetLoadedEvent>()
		.connect<&frame_camera_on_tileset>(registry);

	const entt::entity camera = registry.create();
	registry.emplace<Camera>(camera,
		Camera{ .clearColor = math::Color::fromHex(0x111113) });
	registry.emplace<Relation<RendersTo>>(camera, window);
	registry.emplace<ui::UiPresent>(camera); // present as an image in the UI
	registry.emplace<ActiveCamera>(camera);
	registry.emplace<PerspectiveProjection>(camera);
	registry.emplace<Transform>(camera);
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

	// Register the sidebar panels the app provides (the ui module draws them).
	// The panel captures its camera so it can add/remove PointCloudSettings.
	const entt::entity pointCloudPanel = registry.create();
	registry.emplace<ui::Panel>(pointCloudPanel, ui::Panel{
		.title = ICON_LC_BOX "  Point Cloud###point_cloud",
		.draw = [camera](entt::registry& reg)
		{
			draw_point_cloud_panel(reg, camera);
		},
		.onClose = [camera](entt::registry& reg)
		{
			reg.remove<PointCloudSettings>(camera); // closing = stop rendering
		} });

	// One streamed 3D Tiles point cloud (Cesium ion), framed by the camera once
	// its bounds arrive (see frame_camera_on_tileset). Single window on web.
	const entt::entity tileset = registry.create();
	registry.emplace<Transform>(tileset);
	registry.emplace<tiles3d::Tileset>(tileset, tiles3d::Tileset{
		.ion = tiles3d::CesiumIon{
			.assetId = 4513857, // stadium (point cloud)
			.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2UzMzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9.4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA",
		},
		.maximumScreenSpaceError = 8.0,
	});
	registry.emplace<FramesTileset>(camera, FramesTileset{ tileset });

	// A second streamed tileset: Gaussian splats. Not framed at startup — press
	// "0" to snap the camera to it (see jump_to_splat / SplatJumpTarget).
	const entt::entity splatTileset = registry.create();
	registry.emplace<Transform>(splatTileset);
	registry.emplace<SplatJumpTarget>(splatTileset);
	registry.emplace<tiles3d::Tileset>(splatTileset, tiles3d::Tileset{
		.ion = tiles3d::CesiumIon{
			.assetId = 4770876, // splat bridge (Gaussian splats)
			.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI4MjRiOWIyMS02NTkyLTRjMjgtOTg2ZC05NjBjY2E1NTQ3YzAiLCJpZCI6NDAwNjcxLCJpYXQiOjE3NzMwNDY2Njh9.cNpvKhQSWbGEM555n-a6FaEojSY-WNaZUFPKf9RIiFs",
		},
		.maximumScreenSpaceError = 8.0,
	});

	// Native reference: split-screen on a second window + a second tileset. The
	// web build is single-window (Emscripten GLFW), so this stays disabled.
#if 0
	const entt::entity window2 = registry.create();
	registry.emplace<WindowDescriptor>(window2,
		WindowDescriptor{ .title = "Outpoint Point Cloud" });
	//
	// // Split-screen on window2: camera2 = left half, camera3 = right half.
	const entt::entity camera2 = registry.create();
	registry.emplace<Camera>(camera2,
		Camera{ .clearColor = math::Color::fromHex(0x0c0c0d) });
	registry.emplace<Relation<RendersTo>>(camera2, window2);
	registry.emplace<BlitPresent>(camera2,
		BlitPresent{ .normalizedViewport = math::Rectangle{ 0.0f, 0.0f, 0.5f, 1.0f } }); // left half
	registry.emplace<ActiveCamera>(camera2);
	registry.emplace<PerspectiveProjection>(camera2);
	registry.emplace<Transform>(camera2);
	registry.emplace<GlobeCameraController>(camera2);
	registry.emplace<EdlSettings>(camera2);
	registry.emplace<PointCloudSettings>(camera2,
		PointCloudSettings{
			.kernel = {
				.shape = PointKernelShape::Square
			},
			.interpolation = SurfaceInterpolation{}
		});

	const entt::entity camera3 = registry.create();
	registry.emplace<Camera>(camera3,
		Camera{ .clearColor = math::Color::fromHex(0x0c0c0d) });
	registry.emplace<Relation<RendersTo>>(camera3, window2);
	registry.emplace<BlitPresent>(camera3,
		BlitPresent{ .normalizedViewport = math::Rectangle{ 0.5f, 0.0f, 0.5f, 1.0f } }); // right half
	registry.emplace<ActiveCamera>(camera3);
	registry.emplace<PerspectiveProjection>(camera3);
	registry.emplace<Transform>(camera3);
	registry.emplace<GlobeCameraController>(camera3);
	registry.emplace<EdlSettings>(camera3);
	registry.emplace<PointCloudSettings>(camera3,
		PointCloudSettings{
			.kernel = {
				.shape = PointKernelShape::Square
			},
			.interpolation = SurfaceInterpolation{}
		});
	registry.emplace<GaussianSplatSettings>(camera3);


	const entt::entity tileset = registry.create();
	registry.emplace<Transform>(tileset);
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
	registry.emplace<Transform>(tileset2);
	registry.emplace<tiles3d::Tileset>(tileset2, tiles3d::Tileset{
		.ion = tiles3d::CesiumIon{
			.assetId = 4513857, // stadium (point cloud)
			.accessToken = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2UzMzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9.4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA",
		},
		// Aggressive refinement — load much finer detail (more points).
		.maximumScreenSpaceError = 8.0,
	});

	// Each camera frames its own tileset: primary → splats, secondary → points.
	// camera2 and camera3 both frame the point cloud (split-screen), each at a
	// different angle (see frame_camera_on_tileset).
	registry.emplace<FramesTileset>(camera, FramesTileset{ tileset2 });
	registry.emplace<FramesTileset>(camera2, FramesTileset{ tileset2 });
	registry.emplace<FramesTileset>(camera3, FramesTileset{ tileset });
#endif // tiles3d split-screen + streamed tilesets
}

} // anonymous namespace

void App::run()
{
	// Static so the Engine outlives run() returning on web (the browser drives
	// the loop via emscripten_set_main_loop and holds a pointer to it). Harmless
	// on native, where run() blocks until stop().
	static Engine engine;

	engine.addPlugin(MainPlugin{});
	engine.addPlugin(ThreadPoolPlugin{ 4 });
	engine.addPlugin(TimePlugin{});
	engine.addPlugin(FileSystemPlugin{
		{
			std::pair{"app", OP_APP_ASSETS_DIRECTORY}
		}});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(GlfwPlugin{});
	engine.addPlugin(WindowPlugin{
		.primaryWindowDescriptor = WindowDescriptor{
		.width = 1600,
		.height = 800,
		.title = "Outpoint",
		.isDecorated = true,
		.clearColor = math::Color::fromHex(0x0A0A0B)
		}});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
	engine.addPlugin(ExtractPlugin{});
	engine.addPlugin(SurfacePlugin{});
	engine.addPlugin(ViewPlugin{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(BlitPlugin{});
	engine.addPlugin(CameraControllerPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(ObjectPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(GaussianSplatPlugin{});
	engine.addPlugin(EdlPlugin{});
	engine.addPlugin(tiles3d::TilesPlugin{});
	engine.addPlugin(ui::UiPlugin{});

	OP_ADD_SYSTEM(Main, Startup, setup_scene);
	OP_ADD_SYSTEM(Main, Update, jump_to_splat);

	engine.run();
}

void App::init()
{
	OP_LOG_INFO("{} v{}", settings_.appName,
		std::string(settings_.appVersion));
}

} // namespace app