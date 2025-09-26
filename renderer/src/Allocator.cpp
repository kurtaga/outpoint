#include "renderer/Allocator.hpp"

#include <stdexcept>
#include <future>
#include <string>

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"
#include "renderer/WgpuUtils.hpp"
#include "renderer/Buffer.hpp"

namespace renderer
{
	Allocator::Allocator(WgpuContext& wgpu, Device& device)
		: instance_(wgpu.instance()), device_(device)
	{
	}

	Buffer Allocator::createBuffer(uint64_t size, BufferUsage usage, const char* label)
	{
		wgpu::BufferDescriptor desc{};
		desc.size = size;
		desc.usage = wgpu(usage);
		desc.mappedAtCreation = false; // false implies buffer is created in GPU-only memory (VRAM)
		desc.label = label;

		wgpu::Buffer handle = device_.handle().CreateBuffer(&desc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver buffer creation failed!");
		}

		return Buffer{ handle, size, usage, label ? std::string(label) : std::string{} };
	}

	Buffer Allocator::createBuffer(uint64_t size, wgpu::BufferUsage usage, const char* label)
	{
		wgpu::BufferDescriptor desc{};
		desc.size = size;
		desc.usage = usage;
		desc.mappedAtCreation = false; // false implies buffer is created in GPU-only memory (VRAM)
		desc.label = label;

		wgpu::Buffer handle = device_.handle().CreateBuffer(&desc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver buffer creation failed!");
		}

		return Buffer{ handle, size, usage, label ? std::string(label) : std::string{} };
	}
	
	void Allocator::writeBuffer(Buffer dst, const void* data, uint64_t size)
	{
		// Goes through the staging RAM buffer first, then copied to VRAM device buffer under the hood or if a target buffer is already on RAM then it just writes there, basically takes care of everything under the hood
		device_.queue().WriteBuffer(dst.handle(), 0, data, size); // size in bytes
	}

	void Allocator::copyBuffer(Buffer src, Buffer dst)
	{
		// Create a command encoder
		wgpu::CommandEncoder encoder = device_.handle().CreateCommandEncoder();  

		// Encode the copy command
		encoder.CopyBufferToBuffer(src.handle(), 0, dst.handle(), 0, src.size());

		// Finish encoding and get a command buffer
		wgpu::CommandBuffer commands = encoder.Finish();

		// Submit to the queue for execution
		device_.queue().Submit(1, &commands);
	}
		
	std::vector<uint8_t> Allocator::readMappedBuffer(Buffer src)
	{
		if (!src.canRead())
		{
			throw std::runtime_error("Buffer missing MapRead usage flag");
		}
		
		// Waits for the buffer to be ready, in case it is still being written to
		wgpu_await<wgpu::MapAsyncStatus>(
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

	//std::vector<uint8_t> Allocator::readBuffer(Buffer src)
	//{
	//	// If already mappable, skip staging and copy directly
	//	if (src.canRead())
	//	{
	//		return readMappedBuffer(src);
	//	}

	//	// Create a staging readback buffer on RAM
	//	Buffer staging = createBuffer(src.size(), wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead, "Staging");

	//	// Encode command to copy from VRAM to RAM
	//	copyBuffer(src, staging);

	//	return readMappedBuffer(staging);
	//}

	Texture Allocator::createTexture(uint32_t width, uint32_t height, wgpu::TextureFormat format,
		wgpu::TextureUsage usage, const char* label)
	{
		wgpu::TextureDescriptor desc{};
		desc.size = { width, height, 1 };
		desc.format = format;
		desc.usage = usage;
		desc.mipLevelCount = 1;
		desc.sampleCount = 1;
		desc.dimension = wgpu::TextureDimension::e2D;
		desc.label = label;

		wgpu::Texture handle = device_.handle().CreateTexture(&desc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver texture creation failed!");
		}

		return Texture{ handle, format, width, height, usage, std::string(label) };
	}
}