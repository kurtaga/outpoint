#include "app/App.hpp"

#include <iostream>
#include <span>

#include <glm/glm.hpp>

#include "engine/Engine.hpp"
#include "engine/Renderer.hpp"
#include "engine/components/Camera.hpp"
#include "engine/components/Transform.hpp"
#include "engine/components/OrbitCameraController.hpp"
#include "engine/Systems.hpp"
#include "engine/Query.hpp"
#include "tiles3d/Tileset.hpp"

namespace app
{

App::App(Settings settings)
	: settings_(settings)
{
	init();
}

void App::run()
{
	// Create window.
	platform::Window window{ platform::WindowDesc{
		.width = 1280,
		.height = 720,
		.title = "Outpoint",
		.resizable = false
	} };

	// Create engine.
	engine::Engine engine{ window };

	// Engine services.
	renderer::Device& device = engine.device();
	ecs::World& world = engine.world();

	// Create renderer.
	engine::Renderer renderer{ device, engine::RendererConfig{
		.colorFormat = engine.surface().format(),
		.depthFormat = wgpu::TextureFormat::Depth24Plus,
	} };

	// Load 3D Tiles tileset.
	tiles3d::Tileset tileset(
		{ .url = "https://3d.oslandia.com/3dtiles/eglise_saint_blaise_arles/tileset.json" },
		device, world, engine.threadPool()
	);

	// Create camera.
	auto camera = world.create();
	world.emplace<engine::Transform>(camera);
	world.emplace<engine::Camera>(camera, engine::Camera{
		.viewport = { 0, 0, window.width(), window.height() }
	});
	world.emplace<engine::OrbitCameraController>(camera, engine::OrbitCameraController{
		.target = glm::dvec3(831555.0, 20.7, -6287615.0),
		.distance = 10.0f
	});
	world.emplace<engine::ActiveCamera>(camera);

	// Main loop.
	while (!engine.isCloseRequested())
	{
		engine.pollEvents();
		float dt = engine.tick();

		// Systems
		engine::system::orbitCamera(world, window.input(), dt);

		// Query views from active cameras.
		std::vector<engine::View> views = engine::query::activeViews(world);

		// Update 3D Tiles tileset.
		tileset.update(views);

		engine::RenderTarget target = engine.acquireFrame();

		engine.renderFrame(renderer, target, views);

		engine.presentFrame();
	}
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
