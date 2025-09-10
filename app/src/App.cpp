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
#include "rc/r/TextureGpu.hpp"
#include "rc/r/BitonicParamsCpu.hpp"
#include "rc/r/CameraCpu.hpp"
#include "rc/c/FileToPointCloudCpu.hpp"
#include "rc/c/FileToGaussianSplatCpu.hpp"
#include "rc/c/PointCloudCpuToPointCloudGpu.hpp"
#include "rc/c/BitonicParamsCpuToBufferGpu.hpp"
#include "rc/c/CameraCpuToBufferGpu.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Renderer.hpp"
#include "renderer/SwapchainTarget.hpp"

// debug
#include <algorithm>
#include <limits>
#include <vector>
#include <random>

static bool isSortedAscending(const std::vector<float>& values)
{
	for (size_t i = 1; i < values.size(); ++i)
	{
		if (values[i - 1] > values[i]) {
			std::printf("Not sorted at index %zu: %.4f > %.4f\n",
				i - 1, values[i - 1], values[i]);
			return false;
		}
	}
	return true;
}

static int nextPow2(int n)
{
	int p = 1;
	while (p < n) p <<= 1;
	return p;
}

static void bitonicMerge(std::vector<float>& values, int low, int n, bool asc)
{
	if (n <= 1)
	{
		return;
	}

	int k = n / 2;

	for (int i = low; i < low + k; i++)
	{
		// swap if (a[i] > a[i+k]) == dir
		if ((values[i] > values[i + k]) == asc)
		{
			std::swap(values[i], values[i + k]);
		}
	}
	bitonicMerge(values, low, k, asc);
	bitonicMerge(values, low + k, k, asc);
}

static void bitonicSort(std::vector<float>& values, int low, int n, bool asc)
{
	if (n <= 1)
	{
		return;
	}

	int k = n / 2;

	bitonicSort(values, low, k, true);
	bitonicSort(values, low + k, k, false);

	bitonicMerge(values, low, n, asc);
}

// Debugging
static void debug()
{
	std::vector<float> values = { 12.0f, 4.0f, 7.0f, 9.0f, 2.0f };

	int n = values.size();
	int p2 = nextPow2(n);

	if (p2 != n)
	{
		values.resize(p2, std::numeric_limits<float>::infinity()); // for ascending
	}

	bitonicSort(values, 0, p2, true);

	values.resize(n);

	for (float v : values)
	{
		std::printf("%.0f ", v);
	}

	std::printf("\n");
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
	core::Camera camera{ settings_.width, settings_.height, 45.0f, 0.1f, 1000.0f,
		glm::vec3{0.0f, 0.0f, 0.0f}, glm::quat{1.0f, 0.0f, 0.0f, 0.0f} };

	core::FlyCameraController controller{ 10.0f, 0.01f };

	rrc::Registry registry{};
	registry.addConverter<rc::File, rc::PointCloudCpu>(rc::FileToPointCloudCpu{ true });
	registry.addConverter<rc::File, rc::GaussianSplatCpu>(rc::FileToGaussianSplatCpu{ true });
	registry.addConverter<rc::VectorCpu<float>, rc::BufferGpu>(rc::VectorCpuToBufferGpu<float>{ allocator });
	registry.addConverter<rc::VectorCpu<uint32_t>, rc::BufferGpu>(rc::VectorCpuToBufferGpu<uint32_t>{ allocator });
	registry.addConverter<rc::BufferGpu, rc::VectorCpu<float>>(rc::BufferGpuToVectorCpu<float>{ allocator });
	registry.addConverter<rc::BufferGpu, rc::VectorCpu<uint32_t>>(rc::BufferGpuToVectorCpu<uint32_t>{ allocator });
	registry.addConverter<rc::PointCloudCpu, rc::PointCloudGpu>(rc::PointCloudCpuToPointCloudGpu{ allocator });
	registry.addConverter<rc::GaussianSplatCpu, rc::GaussianSplatGpu>(rc::GaussianSplatCpuToGaussianSplatGpu{ allocator });
	registry.addConverter<rc::CameraCpu, rc::BufferGpu>(rc::CameraCpuToBufferGpu{ allocator });
	registry.addConverter<rc::BitonicParamsCpu, rc::BufferGpu>(rc::BitonicParamsCpuToBufferGpu{ allocator });
	
	registry.create<rc::File>("point_cloud", core::asset("pointclouds/house.las"));
	registry.create<rc::File>("gaussian_splat", core::asset("splats/nike.splat"));
	
	// Debug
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
			depths.push_back(0.0f);
			//depths.push_back(std::numeric_limits<float>::infinity());
		}
	}

	registry.create<rc::GaussianSplatCpu>("reordered_gaussian_splat", gaussians);

	registry.create<rc::VectorCpu<uint32_t>>("indices", std::move(indices));
	registry.create<rc::VectorCpu<float>>("depths", std::move(depths));


	registry.create<rc::BitonicParamsCpu>("bitonicParams");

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
				std::cout << camera.position().x << ", " << camera.position().y << ", " << camera.position().z << std::endl;

				representation.state.view = camera.viewMatrix();
				representation.state.proj = camera.projectionViewMatrix();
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


	bool ok = true;
	for (size_t i = 1; i < indicesRep.data.size(); ++i) {
		if (valuesRep.data[indicesRep.data[i - 1]] < valuesRep.data[indicesRep.data[i]]) {
			std::printf("Not sorted at %zu: %.3f < %.3f\n",
				i - 1, valuesRep.data[indicesRep.data[i - 1]], valuesRep.data[indicesRep.data[i]]);
			ok = false;
			break;
		}
	}
	if (ok) std::puts("Index-sorted correctly!");
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << settings_.appVersion << std::endl;

	debug();
}

void App::mainLoop()
{

}