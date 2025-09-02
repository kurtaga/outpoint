#include "renderer/GpuAllocator.hpp"

#include <stdexcept>
#include <future>
#include <string>

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"
#include "renderer/GpuBuffer.hpp"

namespace renderer
{
	GpuAllocator::GpuAllocator(WgpuContext& wgpu, wgpu::Device& device, wgpu::Queue& queue)
		: instance_(wgpu.instance()), device_(device), queue_(queue)
	{
	}

	GpuBuffer GpuAllocator::createBuffer(uint64_t size, wgpu::BufferUsage usage, const char* label)
	{
		wgpu::BufferDescriptor desc{};
		desc.size = size;
		desc.usage = usage;
		desc.mappedAtCreation = false; // false implies buffer is created in GPU-only memory (VRAM)
		desc.label = label;

		wgpu::Buffer handle = device_.CreateBuffer(&desc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver buffer creation failed!");
		}

		return GpuBuffer{ handle, size, usage, label ? std::string(label) : std::string{} };
	}
	
	void GpuAllocator::writeBuffer(GpuBuffer dst, const void* data, uint64_t size)
	{
		// Goes through the staging RAM buffer first, then copied to VRAM device buffer under the hood or if a target buffer is already on RAM then it just writes there, basically takes care of everything under the hood
		queue_.WriteBuffer(dst.handle(), 0, data, size); // size in bytes
	}

	void GpuAllocator::copyBuffer(GpuBuffer src, GpuBuffer dst)
	{
		// Create a command encoder
		wgpu::CommandEncoder encoder = device_.CreateCommandEncoder();  

		// Encode the copy command
		encoder.CopyBufferToBuffer(src.handle(), 0, dst.handle(), 0, src.size());

		// Finish encoding and get a command buffer
		wgpu::CommandBuffer commands = encoder.Finish();

		// Submit to the queue for execution
		device_.GetQueue().Submit(1, &commands);
	}
		
	std::vector<uint8_t> GpuAllocator::readMappedBuffer(GpuBuffer src)
	{
		if (!src.canRead())
		{
			throw std::runtime_error("Buffer missing MapRead usage flag");
		}
		
		// Waits for the buffer to be ready, in case it is still being written to
		WgpuContext::waitForAsync<wgpu::MapAsyncStatus>(
			instance_,
			[&](auto callback, void* state)
			{
				src.handle().MapAsync(
					wgpu::MapMode::Read,
					0,
					src.size(),
					wgpu::CallbackMode::AllowProcessEvents,
					callback,
					state
				);
			}
		);

		const uint8_t* data = static_cast<const uint8_t*>(src.handle().GetConstMappedRange(0, src.size()));
		std::vector<uint8_t> out(src.size());
		std::memcpy(out.data(), data, src.size());
		src.handle().Unmap();
		return out;
	}

	std::vector<uint8_t> GpuAllocator::readBuffer(GpuBuffer src)
	{
		// If already mappable, skip staging and copy directly
		if (src.canRead())
		{
			return readMappedBuffer(src);
		}

		// Create a staging readback buffer on RAM
		GpuBuffer staging = createBuffer(src.size(), wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead, "Staging");

		// Encode command to copy from VRAM to RAM
		copyBuffer(src, staging);

		return readMappedBuffer(staging);
	}
}