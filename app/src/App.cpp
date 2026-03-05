#include "app/App.hpp"

#include <iostream>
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
#include "engine/PipelinedPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "engine/OrbitCameraPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "tiles3d/Tiles3dPlugin.hpp"

namespace
{

void on_tileset_loaded(entt::registry& registry,
	const tiles3d::Tileset3dLoadEvent& event)
{
	for (auto [entity, orbit] :
		registry.view<engine::OrbitCameraControl>().each())
	{
		// Camera orbits around tileset center in ECEF.
		// Camera-relative rendering in Prepare handles precision.
		orbit.target = event.center;
	}
}

void setup_scene(entt::registry& registry)
{
	auto primaryWindow =
		registry.view<engine::PrimaryWindow>().front();

	entt::entity viewGroup = registry.create();
	registry.emplace<engine::ViewGroup>(viewGroup);

	entt::entity viewGroup2 = registry.create();
	registry.emplace<engine::ViewGroup>(viewGroup2);

	entt::entity camera = registry.create();
	registry.emplace<engine::SyncTo<engine::Render>>(camera);
	registry.emplace<engine::ActiveCamera>(camera);
	registry.emplace<engine::Camera>(camera);
	registry.emplace<engine::PerspectiveProjection>(camera);
	registry.emplace<engine::OrbitCameraControl>(camera);
	registry.emplace<engine::Relation<engine::RendersTo>>(
		camera, primaryWindow);
	registry.emplace<engine::Relation<engine::InViewGroup>>(camera, viewGroup);

	// Listen for tileset root load to center camera.
	auto& dispatcher = registry.ctx().get<entt::dispatcher>();
	dispatcher.sink<tiles3d::Tileset3dLoadEvent>()
		.connect<&on_tileset_loaded>(registry);

	// Test tileset.
	auto& tilesetContext =
		registry.ctx().get<tiles3d::TilesetContext>();
	entt::entity tileset = registry.create();
	registry.emplace<engine::Transform>(tileset);
	registry.emplace<tiles3d::Tileset3dDesc>(tileset, tiles3d::Tileset3dDesc{
		.ion = tiles3d::IonSource{
			.assetId = 4224725,
			.accessToken =
				"eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9."
				"eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2Uz"
				"MzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9."
				"4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA"
			}
		//.uri = "file:///D:/Projects/outpoint/assets/tilesets/demo/tileset.json"
		});

	// Second window.
	entt::entity window2 = registry.create();
	registry.emplace<engine::WindowDesc>(window2, engine::WindowDesc{
		.width = 800, .height = 600, .title = "Second Window"
	});

	entt::entity camera2 = registry.create();
	registry.emplace<engine::SyncTo<engine::Render>>(camera2);
	registry.emplace<engine::ActiveCamera>(camera2);
	registry.emplace<engine::Camera>(camera2);
	registry.emplace<engine::PerspectiveProjection>(camera2);
	registry.emplace<engine::OrbitCameraControl>(camera2);
	registry.emplace<engine::Relation<engine::RendersTo>>(
		camera2, window2);
	registry.emplace<engine::Relation<engine::InViewGroup>>(camera2, viewGroup2);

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
	engine.addPlugin(PipelinedPlugin<Render>{});
	engine.addPlugin(CameraPlugin{});
	engine.addPlugin(VisibilityPlugin{});
	engine.addPlugin(OrbitCameraControlPlugin{});
	engine.addPlugin(RenderGraphPlugin{});
	engine.addPlugin(PointCloudPlugin{});
	engine.addPlugin(tiles3d::Tiles3dPlugin{});

	engine.addSystem<Main, Startup, &setup_scene>();

	engine.run();
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
