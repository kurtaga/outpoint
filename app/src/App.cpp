#include "app/App.hpp"

#include <iostream>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <entt/entt.hpp>

#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/TimePlugin.hpp"
#include "engine/ThreadPoolPlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/RenderGraphPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/TransformPlugin.hpp"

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

	// Add plugins (order matters for dependencies).
	engine.addPlugin(engine::TimePlugin{});
	engine.addPlugin(engine::ThreadPoolPlugin{ settings_.threadPoolThreads });
	engine.addPlugin(engine::WindowPlugin{ platform::WindowDesc{
		.width = settings_.windowHeight,
		.height = settings_.windowWidth,
		.title = settings_.title,
		.resizable = settings_.windowResizable
	}});

	engine.addPlugin(engine::RenderPlugin{});
	engine.addPlugin(engine::RenderGraphPlugin{});
	engine.addPlugin(engine::CameraPlugin{});
	engine.addPlugin(engine::ViewPlugin{});
	engine.addPlugin(engine::PointCloudPlugin{});

	// Create debug camera.
	{
		auto cameraEntity = engine.mainWorld.create();

		engine.mainWorld.emplace<engine::Camera>(cameraEntity, engine::Camera{
			.verticalFov = glm::radians(60.0f),
			.nearPlane = 0.1f,
			.farPlane = 1000.0f
		});

		glm::dmat4 cameraTransform = glm::translate(glm::dmat4{ 1.0 }, glm::dvec3{ 0.0, 0.0, 30.0 });
		engine.mainWorld.emplace<engine::Transform>(cameraEntity, engine::Transform{
			.matrix = cameraTransform
		});
	}

	auto& window = engine.mainWorld.ctx().get<platform::Window>();

	// Main loop.
	while (!window.shouldClose())
	{
		engine.dispatcher.update();

		window.beginFrame();
		window.pollEvents();

		engine.runStage<engine::Stage::Input>();
		engine.runStage<engine::Stage::Update>();
		engine.runStage<engine::Stage::Extract>();
		engine.runStage<engine::Stage::Prepare>();
		engine.runStage<engine::Stage::Queue>();
		engine.runStage<engine::Stage::Draw>();
	}
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
