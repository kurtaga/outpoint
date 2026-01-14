#include "renderer/WgpuInstance.hpp"

#include <webgpu/webgpu_cpp.h>

#include <stdexcept>
#include <iostream>

namespace renderer
{
	WgpuInstance::WgpuInstance()
	{
		wgpu::InstanceDescriptor instanceDesc{};

		instance_ = wgpu::CreateInstance(&instanceDesc);
		if (!instance_)
		{
			throw std::runtime_error("Failed to create WebGPU instance");
		}

		std::cout << "Created WebGPU instance (" << instance_.Get() << ")" << std::endl;
	}

	WgpuInstance::~WgpuInstance()
	{
		// wgpu::Instance releases automatically when ref count hits zero.
		instance_ = nullptr; // explicitly for clarity
	}
}