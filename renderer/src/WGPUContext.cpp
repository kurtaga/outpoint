#include "renderer/WGPUContext.hpp"

#include <webgpu/webgpu_cpp.h>

#include <stdexcept>
#include <iostream>

namespace renderer
{
	void WGPUContext::initialize()
	{
		wgpu::InstanceDescriptor instanceDesc{};

		instance_ = wgpu::CreateInstance(&instanceDesc);
		if (!instance_)
		{
			throw std::runtime_error("Failed to create WebGPU instance");
		}

		std::cout << "Created WebGPU instance (" << instance_.Get() << ")" << std::endl;
	}

	void WGPUContext::createSurface(void* nativeWindowHandle, void* nativeDisplayHandle)
	{
		wgpu::SurfaceSourceWindowsHWND hwndDesc{};

		hwndDesc.hwnd = nativeWindowHandle;
		hwndDesc.hinstance = nativeDisplayHandle;

		wgpu::SurfaceDescriptor surfaceDesc{};
		surfaceDesc.nextInChain = reinterpret_cast<wgpu::ChainedStruct*>(&hwndDesc);

		surface_ = instance_.CreateSurface(&surfaceDesc);

		if (!surface_)
		{
			throw std::runtime_error("Failed to create WebGPU surface");
		}

		std::cout << "Created WebGPU surface (" << surface_.Get() << ") for HWND: " << nativeWindowHandle << std::endl;
	}
}