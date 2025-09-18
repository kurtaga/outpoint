#include "app/App.hpp"

#include <iostream>
#include <future>
#include <chrono>
#include <cstring> 

#include <entt/entt.hpp>

#include "app/Settings.hpp"
#include "platform/Window.hpp"
#include "platform/InputMapper.hpp"
#include "core/Timer.hpp"
#include "core/InputState.hpp"
#include "core/Utils.hpp"
#include "core/Components.hpp"
#include "core/Systems.hpp"
#include "rrc/Registry.hpp"
#include "rc/r/File.hpp"
#include "rc/r/VectorCpu.hpp"
#include "rc/r/BufferGpu.hpp"
#include "rc/r/ArrayGpu.hpp"
#include "rc/r/TextureGpu.hpp"
#include "rc/r/CameraCpu.hpp"
#include "rc/c/FileToPointCloudCpu.hpp"
#include "rc/c/FileToGaussianSplatCpu.hpp"
#include "rc/c/VectorCpuToArrayGpu.hpp"
#include "rc/c/ArrayGpuToVectorCpu.hpp"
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

void uploadTransforms(entt::registry& ecs, renderer::Allocator& allocator, renderer::Buffer& buffer)
{
	auto view = ecs.view<core::Transform, core::Renderable>();
	std::vector<glm::mat4x4> matrices;
	matrices.reserve(view.size_hint());

	uint32_t i = 0;
	for (auto entity : view)
	{
		auto& transform = view.get<core::Transform>(entity);
		auto& renderable = view.get<core::Renderable>(entity);

		renderable.transformIndex = i;

		matrices.push_back(transform.worldMatrix);
		i++;
	}

	allocator.writeBuffer(buffer, matrices.data(),
		matrices.size() * sizeof(glm::mat4x4));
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
	registry.addConverter<rc::VectorCpu<float>, rc::ArrayGpu<float>>(rc::VectorCpuToArrayGpu<float>{ allocator });
	registry.addConverter<rc::VectorCpu<uint32_t>, rc::ArrayGpu<uint32_t>>(rc::VectorCpuToArrayGpu<uint32_t>{ allocator });
	registry.addConverter<rc::LasFile, rc::PointCloudCpu>(rc::FileToPointCloudCpu{ true });
	registry.addConverter<rc::SplatFile, rc::GaussianSplatCpu>(rc::FileToGaussianSplatCpu{ true });
	registry.addConverter<rc::PointCloudCpu, rc::PointCloudGpu>(rc::VectorCpuToArrayGpu<core::Point>{ allocator });
	registry.addConverter<rc::GaussianSplatCpu, rc::GaussianSplatGpu>(rc::VectorCpuToGaussianSplatGpu<core::Gaussian>{ allocator });
	registry.addConverter<rc::CameraCpu, rc::BufferGpu>(rc::CameraCpuToBufferGpu{ allocator });

	// TODO: scene loading and streaming
	rrc::Resource& pointCloudResource = registry.create<rc::LasFile>("point_cloud", core::asset("pointclouds/house.las"));
	rrc::Resource& gaussianSplat1Resource = registry.create<rc::SplatFile>("gaussian_splat", core::asset("splats/plush.splat"));
	rrc::Resource& gaussianSplat2Resource = registry.create<rc::SplatFile>("gaussian_splat2", core::asset("splats/nike.splat"));
	//rrc::Resource& gs3 = registry.create<rc::File>("gaussian_splat2", core::asset("splats/train.splat"));

	registry.create<rc::CameraCpu>("camera");

	registry.create<rc::TextureGpu>("target_color");

	// TODO: separate depth buffer class or maybe framebuffer (color and depth target)
	renderer::Texture depthTexture = allocator.createTexture(settings_.width, settings_.height,
		wgpu::TextureFormat::Depth24Plus, wgpu::TextureUsage::RenderAttachment);

	registry.create<rc::TextureGpu>("target_depth", depthTexture);

	renderer::Renderer renderer{ device, allocator, registry };

	entt::registry ecs;

	auto pointCloud = ecs.create();
	ecs.emplace<core::PointCloud>(pointCloud, pointCloudResource);
	ecs.emplace<core::Transform>(
		pointCloud,
		glm::vec3(20.0f, 50.0f, 0.0f), // position
		glm::quat(1.0f, 0.0f, 0.0f, 0.0f), // rotation
		glm::vec3(10.0f) // scale
	);
	ecs.emplace<core::Renderable>(pointCloud);

	auto gaussianSplat1 = ecs.create();
	ecs.emplace<core::GaussianSplat>(gaussianSplat1, gaussianSplat1Resource);
	ecs.emplace<core::Transform>(
		gaussianSplat1,
		glm::vec3(0.0f, 0.0f, 0.0f), // position
		glm::quat(1.0f, 0.0f, 0.0f, 0.0f), // rotation
		glm::vec3(1.0f) // scale
	);
	//ecs.emplace<core::Renderable>(gaussianSplat1);

	auto gaussianSplat2 = ecs.create();
	ecs.emplace<core::GaussianSplat>(gaussianSplat2, gaussianSplat2Resource);
	ecs.emplace<core::Transform>(
		gaussianSplat2,
		glm::vec3(0.0f, 0.0f, 0.0f), // position
		glm::quat(1.0f, 0.0f, 0.0f, 0.0f), // rotation
		glm::vec3(1.0f) // scale
	);
	//ecs.emplace<core::Renderable>(gaussianSplat2);

	auto cameraEntity = ecs.create();
	ecs.emplace<core::Transform>(
		cameraEntity,
		glm::vec3(10.0f, 10.0f, 10.0f), // position
		glm::quat(1.0f, 0.0f, 0.0f, 0.0f), // rotation
		glm::vec3(1.0f) // scale
	);

	ecs.emplace<core::Camera>(cameraEntity, 57.3f, 0.1f, 1000.0f, glm::vec2(settings_.width, settings_.height),
	static_cast<float>(settings_.width) / static_cast<float>(settings_.height));
	ecs.emplace<core::FlyCameraController>(cameraEntity);
	ecs.emplace<core::ActiveCamera>(cameraEntity);

	constexpr uint32_t maxEntities = 100;
	renderer::Buffer transformsBuffer = allocator.createBuffer(
		maxEntities * sizeof(glm::mat4x4),
		wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst,
		"TransformsBuffer"
		);

	while (!window.shouldClose())
	{
		float dt = timer.tick();

		std::vector<rrc::Resource*> visible;

		core::flyCameraSystem(ecs, inputState, dt);
		core::transformSystem(ecs);
		core::cameraSystem(ecs, registry);
		core::collectVisible(ecs, visible);

		uploadTransforms(ecs, allocator, transformsBuffer);

		renderer.render(swapchainTarget, registry, visible, transformsBuffer);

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

