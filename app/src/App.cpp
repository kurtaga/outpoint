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

	//std::cout << "camera position: " 
	//	<< camera.getPosition()[0]
	//	<< " "
	//	<< camera.getPosition()[1]
	//	<< " "
	//	<< camera.getPosition()[2];

	rrc::Registry registry{};
	registry.addConverter<resources::LasFile, resources::PointCloudCpu>(resources::LasFileToPointCloudCpu{ true });
	registry.addConverter<resources::PointCloudCpu, resources::PointCloudGpu>(resources::PointCloudCpuToPointCloudGpu{ allocator });
	registry.addConverter<resources::CameraCpu, resources::BufferGpu>(resources::CameraCpuToBufferGpu{ allocator });
	
	rrc::Resource& pc = registry.create("pointcloud");
	std::vector<core::Point> points = { 
		{ 0.0, 0.0, 0.0, 0x000000FF }, 
		//{ 0.05f, -0.5f, 0.00f, 0x00FF00FF }, 
		//{ 0.5f, 0.5f, 0.0f, 0xFF0000FF } 
	};
	registry.seed<resources::LasFile>("pointcloud", "D:/Projects/outpoint/data/ljubljana.las");
	registry.add<resources::PointCloudCpu>("pointcloud");
	registry.add<resources::PointCloudGpu>("pointcloud");
	
	rrc::Resource& cam = registry.create("camera");

	//glm::mat4 proj = glm::perspective(glm::radians(45.0f),
	//	float(settings_.width) / float(settings_.height),
	//	0.1f, 100.0f);

	//glm::mat4 view = glm::lookAt(
	//	glm::vec3(0, 0, 5), // eye
	//	glm::vec3(0, 0, 0), // target
	//	glm::vec3(0, 1, 0)  // up
	//);

	//glm::mat4 viewProj = proj * view;
	
	registry.seed<resources::CameraCpu>(
		"camera",
		camera.getViewMatrix(),
		camera.getProjectionMatrix(),
		camera.getViewProjectionMatrix(),
		glm::vec2(camera.getFocal().first, camera.getFocal().second),
		glm::vec2(camera.getWidth(), camera.getHeight()),
		camera.getPosition()
	);
	registry.add<resources::BufferGpu>("camera");

	rrc::Resource& targetColor = registry.create("targetColor");
	registry.add<resources::TextureGpu>("targetColor");

	rrc::Resource& targetDepth = registry.create("targetDepth");
	registry.add<resources::TextureGpu>("targetDepth");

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
	//rrc::Registry registry;
	//rrc::Resource& resource = registry.create();

	//// Register converters
	//registry.registerConverter<resources::VectorIntCPU, resources::DeviceBufferGPU>(resources::CpuToGpu{ allocator });
	//registry.registerConverter<resources::DeviceBufferGPU, resources::ReadbackBufferGPU>(resources::GpuToGpu{ allocator });
	//registry.registerConverter<resources::ReadbackBufferGPU, resources::VectorIntCPU>(resources::GpuToCpu{ allocator });
	//registry.registerConverter<resources::LasFile, resources::PointCloudCpu>(resources::LasToPointCloudCpu{ core::LasReader::Options{ false} });
	//registry.registerConverter<resources::PointCloudGpu, resources::PointCloudCpu>(resources::PointCloudGpuToPointCloudCpu{ allocator });
	//registry.registerConverter<resources::PointCloudCpu, resources::PointCloudGpu>(resources::PointCloudCpuToPointCloudGpu{ allocator });

	//// Add representations
	//resources::VectorIntCPU& vectorCpu = registry.add<resources::VectorIntCPU>(resource);
	//resources::DeviceBufferGPU& bufferGpu = registry.add<resources::DeviceBufferGPU>(resource);
	//resources::ReadbackBufferGPU& readback = registry.add<resources::ReadbackBufferGPU>(resource); // staging readback buffer
	//
	//vectorCpu.data = { 1, 2, 3, 4, 5, 6, 7, 8, 9 }; // alter data
	//registry.touch<resources::VectorIntCPU>(resource);  // mark CPU representation as freshest
	//printVector(vectorCpu.data, "Initial CPU:");

	//bufferGpu = registry.read<resources::DeviceBufferGPU>(resource);
	//registry.touch<resources::DeviceBufferGPU>(resource); // mark GPU representation as freshest

	//vectorCpu.data = { 0 }; // change CPU representation, to see if conversion back will work
	//printVector(vectorCpu.data, "Deleted CPU:");

	//vectorCpu = registry.read<resources::VectorIntCPU>(resource);
	//printVector(vectorCpu.data, "Back from GPU:");

	//rrc::Resource& pc = registry.create();

	//resources::LasFile las = registry.add<resources::LasFile>(pc, "tiny_debug.las");

	//registry.add<resources::PointCloudCpu>(pc);

	//resources::PointCloudCpu pcCpu = registry.read<resources::PointCloudCpu>(pc);

	//printVector(pcCpu.positions, "positions");

	//std::vector<uint8_t> unpacked{};
	//for (uint32_t packed : pcCpu.colors)
	//{
	//	uint8_t r, g, b, a;

	//	core::utils::unpack_rgba8(packed, r, g, b, a);
	//	unpacked.push_back(r);
	//	unpacked.push_back(g);
	//	unpacked.push_back(b);
	//	unpacked.push_back(a);
	//}

	//for (uint8_t v : unpacked) std::cout << int(v) << ' ';
	//std::cout << '\n';

	//printVector(pcCpu.colors, "colors");

	//registry.read<resources::PointCloudGpu>(pc);
	//registry.touch<resources::PointCloudGpu>(pc);
	//registry.read<resources::PointCloudCpu>(pc);

	// Upload the override data to the GPU
	//gpu.write(overrideData.data(), gpu.size())

	//(resource, device, sizeof(int) * points.size(), sizeof(int));
	//resources::GPUBuffer<resources::BufferRole::Readback>& gpuReadback = registry.add<resources::GPUBuffer<resources::BufferRole::Readback>>
		//(resource, device, sizeof(int) * points.size(), sizeof(int));
	// Alter CPU representation

	//gpu = registry.read<resources::GPUBuffer<resources::BufferRole::Default>>(resource);
	//std::vector<int> overrideData(gpu.size() / sizeof(int), 1);

	//// Upload the override data to the GPU
	//gpu.write(overrideData.data(), gpu.size());

	//registry.touch<resources::GPUBuffer<resources::BufferRole::Default>>(resource);

	//cpu = registry.read<resources::CPUBuffer<int>>(resource);
	//printVector(cpu.data);

	//registry.registerConverter<rrc::IntRepresentation, rrc::StringRepresentation>(
	//	[](rrc::IntRepresentation& from, rrc::StringRepresentation& to)
	//	{
	//		switch (from.get())
	//		{
	//		case 1:
	//			to.set("one");
	//			break;
	//		case 2:
	//			to.set("two");
	//			break;
	//		case 3:
	//			to.set("three");
	//			break;
	//		case 4:
	//			to.set("four");
	//			break;
	//		case 5:
	//			to.set("five");
	//			break;
	//		}
	//	}
	//);

	//registry.registerConverter<rrc::StringRepresentation, rrc::IntRepresentation>(
	//	[](rrc::StringRepresentation& from, rrc::IntRepresentation& to)
	//	{
	//		const std::string& str = from.get();
	//		try
	//		{
	//			to.set(std::stoi(str));
	//		}
	//		catch (const std::exception& e)
	//		{
	//			// Optional: log error, fallback to 0
	//			to.set(0);
	//		}
	//	}
	//);
	//	
	//registry.add<rrc::IntRepresentation>(resource, 3);
	//registry.add<rrc::StringRepresentation>(resource, "three");

	//int data1 = registry.read<rrc::IntRepresentation>(resource).get();
	//std::string data2 = registry.read<rrc::StringRepresentation>(resource).get();


	//std::cout << "int rep is: " << data1 << std::endl;
	//std::cout << "string rep is: " << data2 << std::endl;

	//registry.read<rrc::IntRepresentation>(resource).set(4);
	//registry.touch<rrc::IntRepresentation>(resource);
	//
	//data1 = registry.read<rrc::IntRepresentation>(resource).get();
	//data2 = registry.read<rrc::StringRepresentation>(resource).get();
	//std::cout << "int rep is: " << data1 << std::endl;
	//std::cout << "string rep is: " << data2 << std::endl;

	//registry.read< rrc::IntRepresentation>(resource);
	//registry.read< rrc::StringRepresentation>(resource);

	//bool b1 = registry.isLatest< rrc::IntRepresentation>(resource);
	//bool b2 = registry.isLatest< rrc::StringRepresentation>(resource);

	//std::cout << "b1 is: " << b1 << std::endl;
	//std::cout << "b2 is: " << b2 << std::endl;

	//rrc::DAG<std::string, std::string> dag;

	//// Add edges as shown in your diagram
	//dag.addEdge("A", "B", "A->B");
	//dag.addEdge("B", "C", "B->C");
	//dag.addEdge("B", "D", "B->D");
	//dag.addEdge("B", "E", "B->E");
	//dag.addEdge("C", "E", "C->E");
	//dag.addEdge("D", "E", "D->E");
	//dag.addEdge("E", "F", "E->F");
	//dag.addEdge("G", "D", "G->D");

	//// Test paths
	//auto path1 = dag.findPath("A", "F");
	//auto path2 = dag.findPath("G", "F");
	//auto path3 = dag.findPath("C", "F");
	//auto path4 = dag.findPath("F", "A"); // Should fail (no reverse)

	//// Helper lambda to print a path
	//auto printPath = [](const std::optional<std::vector<std::string>>& path) {
	//	if (path)
	//	{
	//		for (const auto& node : *path)
	//			std::cout << node << " ";
	//		std::cout << "\n";
	//	}
	//	else
	//	{
	//		std::cout << "No path found.\n";
	//	}
	//	};

	//std::cout << "Path A -> F: ";
	//printPath(path1);

	//std::cout << "Path G -> F: ";
	//printPath(path2);

	//std::cout << "Path C -> F: ";
	//printPath(path3);

	//std::cout << "Path F -> A: ";
	//printPath(path4);

	//registry.add<rrc::IntRepresentation>(resource, 5);
	//registry.add<rrc::StringRepresentation>(resource, "five");

	//rrc::IntRepresentation* intRepr = registry.read<rrc::IntRepresentation>(resource);
	//std::cout << "data is: " << intRepr->get() << std::endl;
	//intRepr->set(6);
	//registry.write<rrc::IntRepresentation>(resource);

	//rrc::StringRepresentation* strRepr = registry.read<rrc::StringRepresentation>(resource);
	//std::cout << "data is: " << strRepr->get() << std::endl;


	/*core::Timer timer{};

	core::InputState inputState{};

	platform::Window window = platform::Window({
		.width = settings_.width,
		.height = settings_.height,
		.title = settings_.title
	});
	window.bindInputState(&inputState);
	window.initialize();

	renderer::WGPUContext wgpuContext{};
	wgpuContext.initialize();
	wgpuContext.createSurface(window.nativeWindowHandle(), window.nativeDisplayHandle());


	renderer::DeviceContext deviceContext{};
	deviceContext.initialize(wgpuContext.getInstance(), wgpuContext.getSurface());



	while (!window.shouldClose())
	{
		float deltaTime = timer.elapsed();

		window.pollEvents();
	}*/
}
//
