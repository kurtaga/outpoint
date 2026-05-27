#include "renderer/Surface.hpp"

#include <stdexcept>
#include <iostream>

#include "renderer/Device.hpp"
#include "renderer/WgpuInstance.hpp"

namespace renderer
{

Surface::Surface(WgpuInstance& instance, SurfaceWindowHandle handle)
{
#ifdef _WIN32
	wgpu::SurfaceSourceWindowsHWND hwndDesc{};
	hwndDesc.hwnd = handle.window;
	hwndDesc.hinstance = handle.display;

	wgpu::SurfaceDescriptor desc{};
	desc.nextInChain = &hwndDesc;

	surface_ = instance.handle().CreateSurface(&desc);
	if (!surface_)
	{
		throw std::runtime_error("Failed to create WebGPU surface for Windows");
	}
#elif defined(__APPLE__)
	// TODO
#elif defined(__linux__)
	wgpu::SurfaceSourceXlibWindow xlibDesc{};
	xlibDesc.display = handle.display;
	xlibDesc.window = reinterpret_cast<uint64_t>(handle.window);

	wgpu::SurfaceDescriptor desc{};
	desc.nextInChain = &xlibDesc;

	surface_ = instance.handle().CreateSurface(&desc);
	if (!surface_)
	{
		throw std::runtime_error("Failed to create WebGPU surface for Linux/X11");
	}
#else
	throw std::runtime_error("Unsupported platform for Surface creation");
#endif
	std::cout << "Created WebGPU surface for window: " << handle.window << std::endl;
}

void Surface::configure(Device& device, const SurfaceConfig& config)
{
	if (config.width == 0 || config.height == 0)
	{
		throw std::runtime_error("Surface dimensions can not be 0");
	}

	config_ = config;

	// Configure the swapchain.
	// This sets up the texture format, size, and present mode.
	wgpu::SurfaceConfiguration wgpuConfig{};
	wgpuConfig.device = device.handle();
	wgpuConfig.format = config.format;
	wgpuConfig.width = config.width;
	wgpuConfig.height = config.height;
	wgpuConfig.presentMode = config.presentMode;
	// alphaMode: whether the window is treated as solid or transparent.
	wgpuConfig.alphaMode = wgpu::CompositeAlphaMode::Opaque;
	wgpuConfig.usage = wgpu::TextureUsage::RenderAttachment;

	surface_.Configure(&wgpuConfig);
	configured_ = true;

	std::cout << "Configured surface: " << config.width << "x" << config.height
		<< " format=" << static_cast<int>(config.format) << std::endl;
}

void Surface::resize(Device& device, uint32_t width, uint32_t height)
{
	// Reconfigure with new dimensions.
	config_.width = width;
	config_.height = height;

	// Keep other settings.

	configure(device, config_);
}

SurfaceTarget Surface::acquireTarget()
{
	return SurfaceTarget{
		.view = acquireTextureView(),
		.width = config_.width,
		.height = config_.height,
		.format = config_.format
	};
}

void Surface::present()
{
	surface_.Present();
}

wgpu::TextureView Surface::acquireTextureView()
{
	if (!configured_)
	{
		throw std::runtime_error("Surface must be configured before acquireTexture()");
	}

	// Get the next texture from the swapchain.
	wgpu::SurfaceTexture surfaceTexture;
	surface_.GetCurrentTexture(&surfaceTexture);

	if (surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal &&
		surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal)
	{
		throw std::runtime_error("Failed to acquire swapchain texture");
	}

	// Create a view for rendering. The texture itself is owned by the swapchain.
	return surfaceTexture.texture.CreateView();
}

} // namespace renderer
