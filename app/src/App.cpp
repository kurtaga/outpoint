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
#include "core/FlyCameraController.hpp"
#include "core/Utils.hpp"
#include "rrc/Registry.hpp"
#include "rc/r/File.hpp"
#include "rc/r/VectorCpu.hpp"
#include "rc/r/BufferGpu.hpp"
#include "rc/r/ArrayGpu.hpp"
#include "rc/r/TextureGpu.hpp"
#include "rc/r/BitonicParamsCpu.hpp"
#include "rc/r/CameraCpu.hpp"
#include "rc/c/FileToPointCloudCpu.hpp"
#include "rc/c/FileToGaussianSplatCpu.hpp"
#include "rc/c/VectorCpuToArrayGpu.hpp"
#include "rc/c/ArrayGpuToVectorCpu.hpp"
#include "rc/c/BitonicParamsCpuToBufferGpu.hpp"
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

	renderer::Allocator allocator{ wgpu, device };

	renderer::SwapchainTarget swapchainTarget{ surface };
	swapchainTarget.configure(device, settings_.width, settings_.height);

	// TODO: introduce ecs
	core::Camera camera{ settings_.width, settings_.height, 57.3f, 0.1f, 1000.0f,
		glm::vec3{0.0f, 0.0f, 10.0f}, glm::quat{1.0f, 0.0f, 0.0f, 0.0f} };

	core::FlyCameraController controller{ 10.0f, 0.01f };

	rrc::Registry registry{};
	registry.addConverter<rc::VectorCpu<float>, rc::ArrayGpu<float>>(rc::VectorCpuToArrayGpu<float>{ allocator });
	registry.addConverter<rc::VectorCpu<uint32_t>, rc::ArrayGpu<uint32_t>>(rc::VectorCpuToArrayGpu<uint32_t>{ allocator });

	registry.addConverter<rc::File, rc::PointCloudCpu>(rc::FileToPointCloudCpu{ true });
	registry.addConverter<rc::File, rc::GaussianSplatCpu>(rc::FileToGaussianSplatCpu{ true });
	registry.addConverter<rc::PointCloudCpu, rc::PointCloudGpu>(rc::VectorCpuToArrayGpu<core::Point>{ allocator });
	registry.addConverter<rc::GaussianSplatCpu, rc::GaussianSplatGpu>(rc::VectorCpuToGaussianSplatGpu<core::Gaussian>{ allocator });

	registry.addConverter<rc::CameraCpu, rc::BufferGpu>(rc::CameraCpuToBufferGpu{ allocator });

	
	// TODO: scene loading and streaming
	registry.create<rc::File>("point_cloud", core::asset("pointclouds/house.las"));
	rrc::Resource& gs = registry.create<rc::File>("gaussian_splat", core::asset("splats/plush.splat"));
	rrc::Resource& gs2 = registry.create<rc::File>("gaussian_splat2", core::asset("splats/nike.splat"));
	//rrc::Resource& gs3 = registry.create<rc::File>("gaussian_splat2", core::asset("splats/train.splat"));

	registry.create<rc::CameraCpu>("camera");

	registry.create<rc::TextureGpu>("target_color");

	std::vector<rrc::Resource*> visible = { &gs, &gs2 };

	// TODO: separate depth buffer class or maybe framebuffer (color and depth target)
	renderer::Texture depthTexture = allocator.createTexture(settings_.width, settings_.height,
		wgpu::TextureFormat::Depth24Plus, wgpu::TextureUsage::RenderAttachment);

	registry.create<rc::TextureGpu>("target_depth", depthTexture);

	renderer::Renderer renderer{ device, allocator, registry };


	while (!window.shouldClose())
	{
		float dt = timer.tick();

		controller.update(camera, inputState, dt);

		// TODO: registry could automatically detect updates via hash?
		// Currently you upload every frame (for small struct like camera no problem, but important for other things)
		registry.update<rc::CameraCpu>("camera",
			[&](rc::CameraCpu& representation)
			{
				representation.state.view = camera.viewMatrix();
				representation.state.proj = camera.projectionMatrix();
				representation.state.viewProjection = camera.projectionViewMatrix();
				representation.state.focal = glm::vec2(camera.focal().first, camera.focal().second);
				representation.state.viewport = glm::vec2(camera.width(), camera.height());
				representation.state.position = camera.position();
			}
		);

		renderer.render(swapchainTarget, registry, visible);

		window.pollEvents();

		std::string title = std::format("{} ({:.2f})", settings_.title, timer.fps(1.0f));
		window.title(title);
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