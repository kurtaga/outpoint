#include "core/FileSystem.hpp"
#include "engine/CameraControllerPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/EdlPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/FramePlugin.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/ObjectPlugin.hpp"
#include "engine/OrbitCameraController.hpp"
#include "engine/PlatformPlugin.hpp"
#include "engine/PointSplattingPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/SurfaceSplattingPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "gltf/Gltf.hpp"
#include "gltf/GltfPlugin.hpp"
#include "ui/DockingPlugin.hpp"
#include "ui/MenuBar.hpp"
#include "ui/UiPlugin.hpp"
#include "ui/ViewerPlugin.hpp"

using namespace engine;

namespace // anonymous
{

void setup(entt::registry& registry)
{

	auto& fileSystem = registry.ctx().get<core::FileSystem>();
	if (std::optional<std::vector<std::byte>> bytes =
			fileSystem.readBytes("examples://lion.glb"))
	{
		if (std::optional<gltf::LoadedGltfModel> model =
				gltf::read_model(*bytes))
		{
			gltf::spawn(registry, std::move(*model));
		}
	}

	const entt::entity window = registry.view<PrimaryWindow>().front();
	registry.emplace<ui::UiSettings>(window);
	registry.emplace<ui::DockSpace>(window,
		ui::DockSpace{
			.isLocked = true,
			.isTabBarVisible = false,
		});
	registry.emplace<ui::MenuBar>(window);

	const entt::entity visibilityGroup = registry.create();
	registry.emplace<VisibilityGroup>(visibilityGroup);

	const entt::entity camera = registry.create();
	registry.emplace<Camera>(camera,
		Camera{
			.clearColor = registry.get<ui::UiSettings>(window).palette.window,
		});
	registry.emplace<ActiveCamera>(camera);
	registry.emplace<PerspectiveProjection>(camera);
	registry.emplace<LocalTransform>(camera);
	registry.emplace<OrbitCameraController>(camera,
		OrbitCameraController{
			.distance = 7.5f,
			.pitchDeg = 25.0f,
		});
	registry.emplace<Relation<InVisibilityGroup>>(camera, visibilityGroup);
	registry.emplace<Relation<RendersTo>>(camera, window);
	registry.emplace<ui::Viewer>(camera);
	registry.emplace<ui::Dockable>(camera,
		ui::Dockable{
			.title = "Viewer",
			.isClosable = false,
		});
	registry.emplace<SurfaceSplattingParameters>(camera,
		SurfaceSplattingParameters{
			.minSize = 0.01f,
			.distanceSizeGrowthFactor = 0.001f,
		});
	registry.emplace<EdlParameters>(camera);
}

} // anonymous namespace

int main()
{
	// NOTE: keep engine static for web builds.
	// main() unwinds while the browser keeps calling
	// the engine every frame.
	static Engine engine;

	engine.addPlugin(MainPlugin{});
	engine.addPlugin(FramePlugin{});
	engine.addPlugin(FileSystemPlugin{
		.mounts =
			{
				{"examples", OP_EXAMPLES_ASSETS_DIRECTORY},
			},
	});
	engine.addPlugin(HierarchyPlugin{});
	engine.addPlugin(TransformPlugin{});
	engine.addPlugin(PlatformPlugin{});
	engine.addPlugin(gltf::GltfPlugin{});
	engine.addPlugin(WindowPlugin{});
	engine.addPlugin(InputPlugin{});
	engine.addPlugin(RenderPlugin{});
	engine.addPlugin(SurfacePlugin{});
	engine.addPlugin(ViewPlugin{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(CameraControllerPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(ObjectPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(PointSplattingPlugin{});
	engine.addPlugin(SurfaceSplattingPlugin{});
	engine.addPlugin(EdlPlugin{});
	engine.addPlugin(ui::UiPlugin{});
	engine.addPlugin(ui::DockingPlugin{});
	engine.addPlugin(ui::ViewerPlugin{});

	ui::widget::build<ui::MenuBar>(engine);

	OP_ADD_SYSTEM(Main, Startup, setup);

	engine.run();
}
