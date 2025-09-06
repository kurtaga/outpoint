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
#include "core/LasReader.hpp"
#include "core/LasWriter.hpp"
#include "core/Point.hpp"
#include "core/Camera.hpp"
#include "rrc/Registry.hpp"
#include "renderer/WgpuContext.hpp"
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

template <typename T>
void printVector(const std::vector<T>& vec, const std::string& label = "")
{
	if (!label.empty()) {
		std::cout << label << ": ";
	}
	std::cout << "[";
	for (size_t i = 0; i < vec.size(); ++i) {
		std::cout << vec[i];
		if (i + 1 < vec.size()) {
			std::cout << ", ";
		}
	}
	std::cout << "]\n";
}

template <>
void printVector<uint8_t>(const std::vector<uint8_t>& v, const std::string& label) {
	if (!label.empty()) std::cout << label << ": ";
	std::cout << "[";
	for (size_t i = 0; i < v.size(); ++i) {
		std::cout << static_cast<int>(v[i]);
		if (i + 1 < v.size()) std::cout << ", ";
	}
	std::cout << "]\n";
}
App::App(Settings settings)
	: settings_(settings)
{}

App::~App()
{}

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

	window.bindInputState(&inputState);
	window.initialize();

	renderer::WgpuContext wgpu{};

	renderer::SwapchainTarget swapchainTarget{ wgpu, window.hwnd(), window.hinstance() };

	renderer::Device device{ wgpu, &swapchainTarget.surface() };

	swapchainTarget.configureSurface(device.handle(), settings_.width, settings_.height);

	renderer::Allocator allocator{ wgpu, device.handle(), device.queue()};

	renderer::Renderer renderer{ device };
	renderer.initialize();

	core::Camera camera{ settings_.width, settings_.height, 45.0f,
		0.1f, 1000.0f, glm::vec3{0, 0, 0}, 155.0f, 0.0f, 0.0f };


	rrc::Registry registry{};
	registry.addConverter<resources::LasFile, resources::PointCloudCpu>(resources::LasFileToPointCloudCpu{ true });
	registry.addConverter<resources::PointCloudCpu, resources::PointCloudGpu>(resources::PointCloudCpuToPointCloudGpu{ allocator });
	registry.addConverter<resources::CameraCpu, resources::BufferGpu>(resources::CameraCpuToBufferGpu{ allocator });
	
	registry.create<resources::LasFile>("pointcloud", "D:/Projects/outpoint/data/house.las");
	
	registry.create<resources::CameraCpu>("camera",
		camera.getViewMatrix(),
		camera.getProjectionMatrix(),
		camera.getViewProjectionMatrix(),
		glm::vec2(camera.getFocal().first, camera.getFocal().second),
		glm::vec2(camera.getWidth(), camera.getHeight()),
		camera.getPosition()
	);

	registry.create<resources::TextureGpu>("targetColor");

	registry.create<resources::TextureGpu>("targetDepth");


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

