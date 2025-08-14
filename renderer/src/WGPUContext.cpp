#include "renderer/WgpuContext.hpp"

#include <webgpu/webgpu_cpp.h>

#include <stdexcept>
#include <iostream>

namespace renderer
{
	WgpuContext::WgpuContext()
	{
		wgpu::InstanceDescriptor instanceDesc{};

		instance_ = wgpu::CreateInstance(&instanceDesc);
		if (!instance_)
		{
			throw std::runtime_error("Failed to create WebGPU instance");
		}

		std::cout << "Created WebGPU instance (" << instance_.Get() << ")" << std::endl;
	}
}