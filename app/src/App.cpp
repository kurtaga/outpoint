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

namespace
{

void setup_scene(entt::registry& registry)
{
	auto primaryWindow =
		registry.view<engine::PrimaryWindow>().front();

	entt::entity camera = registry.create();
	registry.emplace<engine::SyncTo<engine::Render>>(camera);
	registry.emplace<engine::ActiveCamera>(camera);
	registry.emplace<engine::Camera>(camera);
	registry.emplace<engine::PerspectiveProjection>(camera);
	registry.emplace<engine::OrbitCameraControl>(camera);
	registry.emplace<engine::Relation<engine::RendersTo>>(
		camera, primaryWindow);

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

	engine.addPlugin(engine::TimePlugin{});
	engine.addPlugin(engine::ThreadPoolPlugin{});
	engine.addPlugin(engine::GlfwPlugin{});
	engine.addPlugin(engine::HierarchyPlugin{});
	engine.addPlugin(engine::WindowPlugin{});
	engine.addPlugin(engine::TransformPlugin{});
	engine.addPlugin(engine::InputPlugin{});
	engine.addPlugin(engine::RenderPlugin{});
	engine.addPlugin(engine::PipelinedPlugin<Render>{});
	engine.addPlugin(engine::CameraPlugin{});
	engine.addPlugin(engine::VisibilityPlugin{});
	engine.addPlugin(engine::OrbitCameraControlPlugin{});
	engine.addPlugin(engine::RenderGraphPlugin{});
	engine.addPlugin(engine::PointCloudPlugin{});

	engine.addSystem<Main, Startup, &setup_scene>();

	engine.run();
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
