#pragma once

#include <iostream>

#include <webgpu/webgpu_cpp.h>

#include "resources/representations/BufferGPU.hpp"
#include "renderer/GpuAllocator.hpp"

namespace resources
{
    struct GpuToGpu
	{
        renderer::GpuAllocator allocator;

        void operator()(DeviceBufferGPU& from, resources::ReadbackBufferGPU& to) 
        {
			std::cout << "Converting from GPUDefault to GPUReadback" << std::endl;

            if (!to.handle)
            {
                uint64_t size = from.size;
                to.handle = allocator.createBuffer(size, to.usage);
                to.size = size;
            }
            allocator.copyBufferToBuffer(from.handle, to.handle);
        }
    };

}