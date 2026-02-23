#include "app/App.hpp"

#include <iostream>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <entt/entt.hpp>

#include "platform/Glfw.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/TimePlugin.hpp"
#include "engine/GlfwPlugin.hpp"
#include "engine/SyncPlugin.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/OrbitCameraPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"

namespace app
{

App::App(Settings settings)
	: settings_(settings)
{
	init();
}

void App::run()
{
	engine::Engine engine;

	engine.addPlugin(engine::TimePlugin{});
	engine.addPlugin(engine::ThreadPoolPlugin{
		settings_.threadPoolThreadCount });
	engine.addPlugin(engine::GlfwPlugin{});
	engine.addPlugin(engine::SyncPlugin{});
	engine.addPlugin(engine::HierarchyPlugin{});
	engine.addPlugin(engine::TransformPlugin{});
	engine.addPlugin(engine::WindowPlugin{});
	engine.addPlugin(engine::InputPlugin{});
	engine.addPlugin(engine::RenderPlugin{});
	engine.addPlugin(engine::CameraPlugin{});
	engine.addPlugin(engine::OrbitCameraControlPlugin{});
	engine.addPlugin(engine::PointCloudPlugin{});

	auto& registry = engine.main().registry();

	engine.scheduler().addSystem<engine::Stage::Startup>(
		[&registry]()
		{
			entt::entity window = registry.create();
			registry.emplace<engine::WindowDesc>(window);

			entt::entity camera2 = registry.create();
			registry.emplace<engine::Sync>(camera2);
			registry.emplace<engine::ActiveCamera>(camera2);
			registry.emplace<engine::Camera>(camera2);
			registry.emplace<engine::PerspectiveProjection>(camera2);
			registry.emplace<engine::OrbitCameraControl>(camera2);
			registry.emplace<engine::Relation<engine::RendersTo>>(
				camera2, window);

			// Camera entity (relation to primary window wired in startup).
			entt::entity camera1 = registry.create();
			registry.emplace<engine::Sync>(camera1);
			registry.emplace<engine::ActiveCamera>(camera1);
			registry.emplace<engine::Camera>(camera1);
			registry.emplace<engine::PerspectiveProjection>(camera1);
			registry.emplace<engine::OrbitCameraControl>(camera1);



			auto primaryView = registry.view<engine::PrimaryWindow>();
			OP_CHECK(primaryView.begin() != primaryView.end());
			registry.emplace<engine::Relation<engine::RendersTo>>(
				camera1, primaryView.front());
		});

	// Main loop.
	while (!engine.shouldShutdown())
	{
		engine.scheduler().run();
	}
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
