#pragma once

#include <iostream>
#include <typeindex>

#include <webgpu/webgpu_cpp.h>

#include "resources/representations/VectorCPU.hpp"
#include "resources/representations/BufferGPU.hpp"
#include "renderer/GpuAllocator.hpp"

namespace resources
{

	struct CpuToGpu
	{
		renderer::GpuAllocator& allocator;

		void operator()(VectorIntCPU& from, DeviceBufferGPU& to)
		{
			std::cout << "Converting from Cpu to Gpu" << std::endl;

			if (!to.handle)
			{
				uint64_t size = from.data.size() * sizeof(int);
				to.handle = allocator.createBuffer(size, to.usage);
				to.size = size;
			}
			allocator.writeBuffer(to.handle, from.data.data(), from.data.size() * sizeof(int));
			//to.write(from.data.data(), from.data.size() * sizeof(int));
		}
	};

}