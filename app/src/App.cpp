#include "app/App.hpp"

#include <iostream>
#include <algorithm>
#include <span>

#include <glm/glm.hpp>

#include "engine/Engine.hpp"
#include "engine/Renderer.hpp"
#include "engine/components/Camera.hpp"
#include "engine/components/Transform.hpp"
#include "engine/components/OrbitCameraController.hpp"
#include "core/Utils.hpp"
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
	auto& device = engine.device();
	auto& world = engine.world();

	// Create renderer.
	engine::Renderer renderer{ device, engine::RendererConfig{
		.colorFormat = engine.surface().format(),
		.depthFormat = wgpu::TextureFormat::Depth24Plus,
	} };

	// Load 3D Tiles tileset.
	tiles3d::Tileset tileset(
		//{ .url = "file:///D:/Projects/outpoint/assets/tilesets/demo/tileset.json" },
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
		//.target = glm::vec3(0),
		.target = glm::vec3(15.0f, 2.0f, 15.0f),
		.distance = 10.0f
	});
	world.emplace<engine::ActiveCamera>(camera);

	// Main loop.
	while (!window.shouldClose())
	{
		// Update game logic.
		engine.update();

		// Get active views (computed once, used for both tileset and render).
		auto views = engine.activeViews();

		// Update tileset with views (cesium-native needs this for LOD).
		tileset.update(views);

		// Render.
		engine.render(renderer, views);
	}
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << std::string(settings_.appVersion) << std::endl;
}

} // namespace app
