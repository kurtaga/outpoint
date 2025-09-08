#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 

#include "app/Settings.hpp"
#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/Camera.hpp"
#include "core/Utils.hpp"
#include "rrc/Registry.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp";
#include "renderer/Renderer.hpp";
#include "renderer/SwapchainTarget.hpp"
#include "resources/representations/PointCloudCpu.hpp"
#include "resources/representations/PointCloudGpu.hpp"
#include "resources/representations/LasFile.hpp"
#include "resources/representations/Framebuffer.hpp"
#include "resources/converters/LasFileToPointCloudCpu.hpp"
#include "resources/converters/PointCloudCpuToPointCloudGpu.hpp"

App::App(Settings settings)
	: settings_(settings)
{
}

App::~App()
{
}

void App::run()
{
	init();
	mainLoop();

	core::Timer timer{};

	core::InputState inputState{};

	platform::Window window = platform::Window({
		.width = settings_.width,
		.height = settings_.height,
		.title = settings_.title
		});

	window.bind(&inputState);
	window.init();

	renderer::WgpuContext wgpu{};

	renderer::Surface surface(wgpu.instance(), window.hwnd(), window.hinstance());

	renderer::Device device{ wgpu, &surface };

	renderer::SwapchainTarget swapchainTarget{ surface };
	swapchainTarget.configure(device, settings_.width, settings_.height);

	renderer::Allocator allocator{ wgpu, device };

	renderer::Renderer renderer{ device };

	core::Camera camera{ settings_.width, settings_.height, 45.0f,
		0.1f, 1000.0f, glm::vec3{0, 0, 0}, 155.0f, 0.0f, 0.0f };

	rrc::Registry registry{};
	registry.addConverter<resources::LasFile, resources::PointCloudCpu>
		(resources::LasFileToPointCloudCpu{ true });
	registry.addConverter<resources::PointCloudCpu, resources::PointCloudGpu>
		(resources::PointCloudCpuToPointCloudGpu{ allocator });
	registry.addConverter<resources::CameraCpu, resources::BufferGpu>
		(resources::CameraCpuToBufferGpu{ allocator });
	
	registry.create<resources::LasFile>("pointcloud", core::asset("pointclouds/house.las"));
	
	registry.create<resources::CameraCpu>("camera",
		camera.getViewMatrix(),
		camera.getProjectionMatrix(),
		camera.getViewProjectionMatrix(),
		glm::vec2(camera.getFocal().first, camera.getFocal().second),
		glm::vec2(camera.getWidth(), camera.getHeight()),
		camera.getPosition()
	);

	registry.create<resources::TextureGpu>("targetColor");

	// TODO: separate depth buffer class or maybe framebuffer (color and depth target)
	renderer::Texture depthTexture = allocator.createTexture(settings_.width,
		settings_.height, wgpu::TextureFormat::Depth24Plus, wgpu::TextureUsage::RenderAttachment);

	registry.create<resources::TextureGpu>("targetDepth", depthTexture);

	while (!window.shouldClose())
	{
		renderer.render(swapchainTarget, registry);

		window.pollEvents();
	}
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << settings_.appVersion << std::endl;
}

void App::mainLoop()
{

}

