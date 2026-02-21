#include "app/App.hpp"

#include <iostream>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <entt/entt.hpp>

#include "platform/Glfw.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/TimePlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/GlfwPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/SyncPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/DemoTrianglePlugin.hpp"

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
	engine.addPlugin(engine::WindowPlugin{});
	engine.addPlugin(engine::InputPlugin{});
	engine.addPlugin(engine::SyncPlugin{});
	engine.addPlugin(engine::RenderPlugin{});
	engine.addPlugin(engine::DemoTrianglePlugin{});

	entt::entity window = engine.main().registry().create();
	engine.main().registry().emplace<engine::WindowDesc>(window, engine::WindowDesc{});
	engine.main().registry().emplace<engine::SyncEntity>(window);
	engine.main().registry().emplace<engine::DemoTriangle>(window,
		engine::DemoTriangle{ .clearColor = { .r = 0.1f, .b = 0.2f },
			.triangleColor = { .r = 1.0f, .g = 0.3f, .b = 0.1f } });

	entt::entity window2 = engine.main().registry().create();
	engine.main().registry().emplace<engine::WindowDesc>(window2, engine::WindowDesc{});
	engine.main().registry().emplace<engine::PrimaryWindow>(window2);
	engine.main().registry().emplace<engine::SyncEntity>(window2);
	engine.main().registry().emplace<engine::DemoTriangle>(window2,
		engine::DemoTriangle{ .clearColor = { 0.0f, 0.2f, 0.1f },
			.triangleColor = { 0.2f, 0.6f, 1.0f } });

	// Main loop.
	while (!engine.shouldShutdown())
	{
		engine.scheduler().runAll();
	}
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
