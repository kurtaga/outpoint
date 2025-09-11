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
#include "rc/r/ArrayBufferGpu.hpp"
#include "rc/r/TextureGpu.hpp"
#include "rc/r/BitonicParamsCpu.hpp"
#include "rc/r/CameraCpu.hpp"
#include "rc/c/FileToPointCloudCpu.hpp"
#include "rc/c/FileToGaussianSplatCpu.hpp"
#include "rc/c/VectorCpuToArrayBufferGpu.hpp"
#include "rc/c/ArrayBufferGpuToVectorCpu.hpp"
#include "rc/c/BitonicParamsCpuToBufferGpu.hpp"
#include "rc/c/CameraCpuToBufferGpu.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Renderer.hpp"
#include "renderer/SwapchainTarget.hpp"

static int nextPow2(int n)
{
	int p = 1;
	while (p < n) p <<= 1;
	return p;
}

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

	renderer::Renderer renderer{ device, allocator };

	// TODO: introduce ecs, camera becomes component   
	core::Camera camera{ settings_.width, settings_.height, 57.3f, 0.1f, 1000.0f,
		glm::vec3{0.0f, 0.0f, 10.0f}, glm::quat{1.0f, 0.0f, 0.0f, 0.0f} };

	core::FlyCameraController controller{ 10.0f, 0.01f };

	rrc::Registry registry{};
	registry.addConverter<rc::VectorCpu<float>, rc::ArrayBufferGpu<float>>(rc::VectorCpuToArrayBufferGpu<float>{ allocator });
	registry.addConverter<rc::VectorCpu<uint32_t>, rc::ArrayBufferGpu<uint32_t>>(rc::VectorCpuToArrayBufferGpu<uint32_t>{ allocator });
	registry.addConverter<rc::ArrayBufferGpu<float>, rc::VectorCpu<float>>(rc::ArrayBufferGpuToVectorCpu<float>{ allocator });
	registry.addConverter<rc::ArrayBufferGpu<uint32_t>, rc::VectorCpu<uint32_t>>(rc::ArrayBufferGpuToVectorCpu<uint32_t>{ allocator });

	registry.addConverter<rc::File, rc::PointCloudCpu>(rc::FileToPointCloudCpu{ true });
	registry.addConverter<rc::File, rc::GaussianSplatCpu>(rc::FileToGaussianSplatCpu{ true });
	registry.addConverter<rc::PointCloudCpu, rc::PointCloudGpu>(rc::VectorCpuToArrayBufferGpu<core::Point>{ allocator });
	registry.addConverter<rc::GaussianSplatCpu, rc::GaussianSplatGpu>(rc::VectorCpuToArrayBufferGpu<core::Gaussian>{ allocator });

	registry.addConverter<rc::CameraCpu, rc::BufferGpu>(rc::CameraCpuToBufferGpu{ allocator });
	registry.addConverter<rc::BitonicParamsCpu, rc::BufferGpu>(rc::BitonicParamsCpuToBufferGpu{ allocator });
	
	registry.create<rc::File>("point_cloud", core::asset("pointclouds/house.las"));
	registry.create<rc::File>("gaussian_splat", core::asset("splats/nike.splat"));
	
	//// Debug
	size_t gsSize = registry.get<rc::GaussianSplatGpu>("gaussian_splat").buffer.size();
	size_t gsCount = registry.get<rc::GaussianSplatGpu>("gaussian_splat").count;

	std::vector<uint32_t> indices;
	std::vector<float> depths;
	std::vector<core::Gaussian> gaussians;
	indices.reserve(nextPow2(gsCount));
	for (size_t i = 0; i < nextPow2(gsCount); i++)
	{
		indices.push_back(i);

		if (i < gsCount)
		{
			depths.push_back(0.0f);
			gaussians.push_back(core::Gaussian{});
		}
		else
		{
			//depths.push_back(0.0f);
			//depths.push_back(std::numeric_limits<float>::infinity());
		}
	}

	registry.create<rc::GaussianSplatCpu>("reordered_gaussian_splat", gaussians);

	registry.create<rc::VectorCpu<uint32_t>>("indices", std::move(indices));
	registry.create<rc::VectorCpu<float>>("depths", std::move(depths));

	registry.create<rc::CameraCpu>("camera");

	registry.create<rc::TextureGpu>("target_color");

	// TODO: separate depth buffer class or maybe framebuffer (color and depth target)
	renderer::Texture depthTexture = allocator.createTexture(settings_.width,
		settings_.height, wgpu::TextureFormat::Depth24Plus, wgpu::TextureUsage::RenderAttachment);

	registry.create<rc::TextureGpu>("target_depth", depthTexture);

	while (!window.shouldClose())
	{
		controller.update(camera, inputState, timer.elapsed());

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

		renderer.render(swapchainTarget, registry);

		window.pollEvents();
	}

	auto& valuesRep = registry.get<rc::VectorCpu<float>>("depths");
	auto& indicesRep = registry.get<rc::VectorCpu<uint32_t>>("indices");
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << settings_.appVersion << std::endl;
}

void App::mainLoop()
{

}