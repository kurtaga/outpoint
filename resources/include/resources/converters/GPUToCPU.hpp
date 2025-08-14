#pragma once

#include <iostream>

#include <webgpu/webgpu_cpp.h>

#include "resources/representations/BufferGPU.hpp"
#include "resources/representations/VectorCPU.hpp"
#include "renderer/GpuAllocator.hpp"

namespace resources
{

	struct GpuToCpu
	{
		renderer::GpuAllocator& allocator;

		void operator()(ReadbackBufferGPU& from, VectorIntCPU& to)
		{
			std::cout << "Converting from GPUReadbackBuffer to CPUBuffer" << std::endl;

			std::vector<uint8_t> bytes = allocator.readback(from.handle, from.size, 0);
			const size_t count = bytes.size() / sizeof(int);
			to.data.resize(count);
			std::memcpy(to.data.data(), bytes.data(), bytes.size());


		}
	};
}