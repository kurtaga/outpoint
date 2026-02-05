#include "app/App.hpp"

#include <iostream>
#include <span>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "engine/Engine.hpp"
#include "engine/Renderer.hpp"
#include "engine/Components.hpp"
#include "engine/Systems.hpp"
#include "engine/Queries.hpp"
#include "engine/Factories.hpp"
#include "engine/Primitives.hpp"
#include "tiles3d/Tileset.hpp"

#include "core/SplatReader.hpp"
#include "core/Utils.hpp"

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

	// Store engine services.
	renderer::Device& device = engine.device();
	ecs::World& world = engine.world();

	// Create renderer.
	engine::Renderer renderer{ device, engine::RendererConfig{
		.colorFormat = engine.surface().format(),
		.depthFormat = wgpu::TextureFormat::Depth24Plus,
	} };

	// Create camera.
	auto camera = world.create();
	world.emplace<engine::Transform>(camera);
	world.emplace<engine::Camera>(camera, engine::Camera{
		.viewport = { 0, 0, window.width(), window.height() }
		});
	world.emplace<engine::GlobeCameraController>(camera,
		engine::GlobeCameraController{
			.distance = 1000.0
		});
	world.emplace<engine::ActiveCamera>(camera);

	// Load 3D Tiles tileset.
	tiles3d::TilesetDesc webTilesetDesc{
		.uri =
			"https://3d.oslandia.com/"
			"3dtiles/eglise_saint_blaise_arles/tileset.json"
	};

	tiles3d::TilesetDesc ionTilesetDesc{
		.ion = tiles3d::IonSource{
			.assetId = 4224725,
			.accessToken =
				"eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9."
				"eyJqdGkiOiI1Y2JiMzJlNC0yY2EyLTQxZWYtYmZmMi01M2Uz"
				"MzIwMTJkMDkiLCJpZCI6MjM5NDExLCJpYXQiOjE3MjU1NTU5NjZ9."
				"4XmLbod17iM-322BjfgVF8SqbWlrkmloyrAmyD6bGUA"
		}
	};

	tiles3d::Tileset tileset{ ionTilesetDesc, device, world,
		engine.threadPool() };

	tileset.onRootLoaded(
		[&](const glm::dvec3 center)
		{
			std::cout << "Moved camera to tileset center at: (" << center.x <<
				", " << center.y << ", " << center.z << ")" << std::endl;
			auto& ctrl = world.get<engine::GlobeCameraController>(camera);
			// Set camera target to tileset center.
			ctrl.target = center;

			// Test: Load a gaussian splat at tileset center.
			size_t splatCount = 0;
			std::vector<glm::vec3> positions;
			std::vector<glm::vec3> scales;
			std::vector<glm::quat> rotations;
			std::vector<uint32_t> colors;

			core::SplatReader::read(
				core::asset("splats/nike.splat"),
				{ .centerOnZero = true },
				splatCount, positions, scales, rotations, colors);

			if (splatCount > 0)
			{
				std::vector<engine::Gaussian> gaussians(splatCount);
				for (size_t i = 0; i < splatCount; ++i)
				{
					gaussians[i] = {
						.position = positions[i],
						._pad0 = 0.0f,
						.scale = scales[i],
						._pad1 = 0.0f,
						.rotation = rotations[i],
						.sh_dc = colors[i],
						.opacity = 1.0f,
						._pad2 = 0.0f,
						._pad3 = 0.0f,
					};
				}

				// Place splat at tileset center with 90° Z rotation.
				glm::dmat4 worldMatrix = glm::translate(glm::dmat4(1.0), center);
				worldMatrix = glm::rotate(worldMatrix, glm::radians(90.0), glm::dvec3(0.0, 0.0, 1.0));

				auto splatEntity = engine::factory::create_gaussian_splat(
					device, world, gaussians, worldMatrix);

				std::cout << "Loaded " << splatCount << " gaussians" << std::endl;
			}
		}
	);

	// Main loop.
	while (!engine.isCloseRequested())
	{
		engine.pollEvents();
		float dt = engine.tick();

		// Run systems.
		engine::system::globe_camera(world, window.input(), dt);

		// Query views from active cameras.
		std::vector<engine::View> views = engine::query::active_views(world);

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
