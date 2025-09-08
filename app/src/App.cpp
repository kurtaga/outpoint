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
#include "rc/r/File.hpp"
#include "rc/r/VectorCpu.hpp"
#include "rc/r/BufferGpu.hpp"
#include "rc/r/TextureGpu.hpp"
#include "rc/r/CameraCpu.hpp"
#include "rc/c/FileToPointCloudCpu.hpp"
#include "rc/c/FileToGaussianSplatCpu.hpp"
#include "rc/c/PointCloudCpuToPointCloudGpu.hpp"
#include "rc/c/CameraCpuToBufferGpu.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Renderer.hpp"
#include "renderer/SwapchainTarget.hpp"

App::App(Settings settings)
	: settings_(settings)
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

	// TODO: introduce ecs, camera becomes component   
	core::Camera camera{ settings_.width, settings_.height, 45.0f,
		0.1f, 1000.0f, glm::vec3{0, 0, 0}, 150.0f, 40.0f, 30.0f };

	rrc::Registry registry{};
	registry.addConverter<rc::File, rc::PointCloudCpu>(rc::FileToPointCloudCpu{ true });
	registry.addConverter<rc::File, rc::GaussianSplatCpu>(rc::FileToGaussianSplatCpu{ true });
	registry.addConverter<rc::PointCloudCpu, rc::PointCloudGpu>(rc::PointCloudCpuToPointCloudGpu{ allocator });
	registry.addConverter<rc::GaussianSplatCpu, rc::GaussianSplatGpu>(rc::GaussianSplatCpuToGaussianSplatGpu{ allocator });
	registry.addConverter<rc::CameraCpu, rc::BufferGpu>(rc::CameraCpuToBufferGpu{ allocator });
	
	registry.create<rc::File>("point_cloud", core::asset("pointclouds/house.las"));
	registry.create<rc::File>("gaussian_splat", core::asset("splats/nike.splat"));
	
	registry.create<rc::CameraCpu>("camera",
		camera.getViewMatrix(),
		camera.getProjectionMatrix(),
		camera.getViewProjectionMatrix(),
		glm::vec2(camera.getFocal().first, camera.getFocal().second),
		glm::vec2(camera.getWidth(), camera.getHeight()),
		camera.getPosition()
	);

	registry.create<rc::TextureGpu>("target_color");

	// TODO: separate depth buffer class or maybe framebuffer (color and depth target)
	renderer::Texture depthTexture = allocator.createTexture(settings_.width,
		settings_.height, wgpu::TextureFormat::Depth24Plus, wgpu::TextureUsage::RenderAttachment);

	registry.create<rc::TextureGpu>("target_depth", depthTexture);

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

