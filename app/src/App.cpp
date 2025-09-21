#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 
#include <cassert>

#include <entt/entt.hpp>

#include "app/Settings.hpp"
#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "rrc/Registry.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/Utils.hpp"
#include "rc/Transform.hpp"
#include "rc/Camera.hpp"
#include "rc/PointCloud.hpp"
#include "rc/GaussianSplat.hpp"
#include "renderer/WgpuContext.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Device.hpp"
#include "renderer/SwapchainTarget.hpp"
#include "renderer/Allocator.hpp"


App::App(Settings settings)
	: settings_(settings)
{
}

void App::run()
{
	init();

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

	rrc::Registry registry{};

	auto tRes1 = registry.load<rrc::Transform>(glm::vec3{1.0, 2.0, 3.0});
	auto trs = registry.get<rrc::Transform::Trs>(tRes1);
	std::cout << "trs: " << trs.translation.x << ", " << trs.translation.y << ", " << trs.translation.z << std::endl;
	
	registry.convert<rrc::Transform::Trs, rrc::Transform::Matrix>(tRes1);

	std::cout << registry.get<rrc::Transform::Matrix>(tRes1).matrix[3][0] << ", "
		<< registry.get<rrc::Transform::Matrix>(tRes1).matrix[3][1] << ", "
		<< registry.get<rrc::Transform::Matrix>(tRes1).matrix[3][2] << std::endl;

	registry.convert<rrc::Transform::Matrix, rrc::Transform::Gpu>(tRes1, allocator);

	registry.convert<rrc::Transform::Gpu, rrc::Transform::Matrix>(tRes1, allocator);

	std::cout << registry.get<rrc::Transform::Matrix>(tRes1).matrix[3][0] << ", "
		<< registry.get<rrc::Transform::Matrix>(tRes1).matrix[3][1] << ", "
		<< registry.get<rrc::Transform::Matrix>(tRes1).matrix[3][2] << std::endl;

	auto pcRes1 = registry.load<rrc::PointCloud>(core::asset("pointclouds/house.las"));
	auto pcRes2 = registry.load<rrc::PointCloud>(core::asset("pointclouds/house.las"));
	auto pcRes3 = registry.load<rrc::PointCloud>(core::asset("pointclouds/house.las"));

	assert(pcRes1.id == pcRes2.id);

	registry.convert<rrc::PointCloud::File, rrc::PointCloud::Cpu>(pcRes1, core::LasReaderOptions{ true });

	std::cout << "pc: " << registry.get<rrc::PointCloud::Cpu>(pcRes1).data[0].position.x << std::endl;

	registry.convert<rrc::PointCloud::Cpu, rrc::PointCloud::Gpu>(pcRes1, allocator);
	registry.convert<rrc::PointCloud::Gpu, rrc::PointCloud::Cpu>(pcRes1, allocator);

	std::cout << "pc: " << registry.get<rrc::PointCloud::Cpu>(pcRes1).data[0].position.x << std::endl;

	auto gsRes1 = registry.load<rrc::GaussianSplat>(core::asset("splats/nike.splat"));
	auto gsRes2 = registry.load<rrc::GaussianSplat>(core::asset("splats/plush.splat"));

	//auto gsRes3 = rrc::ResourceHandle<rrc::Any>(gsRes1);

	auto& gsFile = registry.get<rrc::GaussianSplat::File>(gsRes1);

	std::cout << "Splat file has " << gsFile.path << " path." << std::endl;
	//
	//auto transformRes = registry.load<rrc::Transform>(
	//	glm::vec3(0.0f),
	//	glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
	//	glm::vec3(1.0f));

	//auto cameraRes = registry.load<rrc::Camera>();

	//registry.convert<rrc::PointCloudFile, rrc::PointCloudCpu>(pcRes1, core::LasReaderOptions{ true });
	//registry.convert<rrc::PointCloudCpu, rrc::PointCloudGpu>(pcRes1, allocator);

	//registry.convert<rrc::PointCloudFile, rrc::PointCloudCpu>(pcRes2, core::LasReaderOptions{ true });
	//registry.convert<rrc::PointCloudCpu, rrc::PointCloudGpu>(pcRes2, allocator);

	registry.convert<rrc::GaussianSplat::File, rrc::GaussianSplat::Cpu>(gsRes1, core::SplatReaderOptions{ true });
	registry.convert<rrc::GaussianSplat::Cpu, rrc::GaussianSplat::Gpu>(gsRes1, allocator);

	//registry.convert<rrc::GaussianSplat::File, rrc::GaussianSplat::Cpu>(gsRes2, core::SplatReaderOptions{ true });
	//registry.convert<rrc::GaussianSplat::Cpu, rrc::GaussianSplat::Gpu>(gsRes2, allocator);

	//registry.convert<rrc::Transform::Cpu::TRS, rrc::Transform::Cpu::Matrix>(transformRes);
	//registry.convert<rrc::Transform::Cpu::Matrix, rrc::Transform::Gpu::Matrix>(transformRes, allocator);

	//registry.convert<rrc::Camera::Cpu, rrc::Camera::Gpu>(cameraRes, allocator);
		
	//entt::registry ecs;

	//auto pointCloud = ecs.create();
	//ecs.emplace<core::PointCloud>(pointCloud, pcRes1);
	//ecs.emplace<core::Transform>(
	//	pointCloud,
	//	glm::vec3(20.0f, 50.0f, 0.0f), // position
	//	glm::quat(1.0f, 0.0f, 0.0f, 0.0f), // rotation
	//	glm::vec3(10.0f) // scale
	//);
	//ecs.emplace<core::Renderable>(pointCloud);

	//auto gaussianSplat1 = ecs.create();
	//ecs.emplace<core::GaussianSplat>(gaussianSplat1, gsRes1);
	//ecs.emplace<core::Transform>(
	//	gaussianSplat1,
	//	glm::vec3(0.0f, 0.0f, 0.0f),
	//	glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
	//	glm::vec3(1.0f)
	//);
	//ecs.emplace<core::Renderable>(gaussianSplat1);

	//auto gaussianSplat2 = ecs.create();
	//ecs.emplace<core::GaussianSplat>(gaussianSplat2, gsRes2);
	//ecs.emplace<core::Transform>(
	//	gaussianSplat2,
	//	glm::vec3(0.0f, 0.0f, 0.0f),
	//	glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
	//	glm::vec3(1.0f)
	//);
	//ecs.emplace<core::Renderable>(gaussianSplat2);

	//auto cameraEntity = ecs.create();
	//ecs.emplace<core::Transform>(
	//	cameraEntity,
	//	glm::vec3(-10.0f, 10.0f, 6.0f),
	//	glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
	//	glm::vec3(4.0f)
	//);
	//ecs.emplace<core::Camera>(cameraEntity, 57.3f, 0.1f, 1000.0f, glm::vec2(settings_.width, settings_.height),
	//static_cast<float>(settings_.width) / static_cast<float>(settings_.height));
	//ecs.emplace<core::FlyCameraController>(cameraEntity);
	//ecs.emplace<core::ActiveCamera>(cameraEntity);

	//renderer::Renderer renderer{ device, allocator, registry };

	//while (!window.shouldClose())
	//{
	//	float dt = timer.tick();

	//	renderer::FrameInput frameInput{};
	//	frameInput.renderItems = { 
	//		renderer::FrameRenderItem{pcRes1.raw(), transformRes},
	//		renderer::FrameRenderItem{pcRes2.raw(), transformRes},
	//		renderer::FrameRenderItem{gsRes1.raw(), transformRes},
	//		renderer::FrameRenderItem{gsRes2.raw(), transformRes},
	//	};
	//	frameInput.camera = { cameraRes };

	//	renderer.render(registry, frameInput, swapchainTarget);

	//	window.pollEvents();

	//	std::string title = std::format("{} ({:.2f})", settings_.title, timer.fps(1.0f));
	//	window.title(title);
	//}
}

void App::init()
{
	std::cout << "App name: " << settings_.appName << std::endl;
	std::cout << "App version: " << settings_.appVersion << std::endl;
}

