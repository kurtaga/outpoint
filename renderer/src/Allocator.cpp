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
		desc.usage = to_wgpu(usage);
		desc.mappedAtCreation = false; // false implies buffer is created in GPU-only memory (VRAM)
		desc.label = label;

		wgpu::Buffer handle = device_.handle().CreateBuffer(&desc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver buffer creation failed!");
		}

		return Buffer{ handle, size, usage, label ? std::string(label) : std::string{} };
	}
	
	void Allocator::writeBuffer(Buffer& dst, const void* data, uint64_t size)
	{
		writeBuffer(dst, data, 0, size);
	}

	void Allocator::writeBuffer(Buffer& dst, const void* data, uint64_t offset, uint64_t size)
	{
		// Goes through the staging RAM buffer first, 
		// then copied to VRAM device buffer under the hood or 
		// if a target buffer is already on RAM then it just writes there, 
		// basically takes care of everything under the hood
		device_.queue().WriteBuffer(dst.handle(), offset, data, size); // size in bytes
	}

	void Allocator::copyBuffer(Buffer& src, Buffer& dst)
	{
		copyBuffer(src, 0, dst, 0, src.size());
	}

	void Allocator::copyBuffer(Buffer& src, uint64_t srcOffset, Buffer& dst, uint64_t dstOffset, uint64_t size)
	{
		// Create a command encoder
		wgpu::CommandEncoder encoder = device_.handle().CreateCommandEncoder();

		// Encode the copy command
		encoder.CopyBufferToBuffer(src.handle(), srcOffset, dst.handle(), dstOffset, size);

		// Finish encoding and get a command buffer
		wgpu::CommandBuffer commands = encoder.Finish();

		// Submit to the queue for execution
		device_.queue().Submit(1, &commands);
	}
		
	std::vector<uint8_t> Allocator::readMappedBuffer(Buffer& mappedSrc, uint64_t offset, uint64_t size)
	{
		if (!mappedSrc.canRead())
		{
			throw std::runtime_error("Buffer missing MapRead usage flag");
		}
		
		// Waits for the buffer to be ready, in case it is still being written to
		wgpu_await<wgpu::MapAsyncStatus>(
			instance_,
			[&](auto callback, void* state)
			{
				mappedSrc.handle().MapAsync(
					wgpu::MapMode::Read,
					offset,
					size,
					wgpu::CallbackMode::AllowProcessEvents,
					callback,
					state
				);
			}
		);

		const uint8_t* data = static_cast<const uint8_t*>(mappedSrc.handle().GetConstMappedRange(0, size));
		std::vector<uint8_t> out(size);
		std::memcpy(out.data(), data, size);
		mappedSrc.handle().Unmap();
		return out;
	}

	// TODO: add 3D texture support, probably have to create TextureDesc and use that
	// both here and in Texture class
	Texture Allocator::createTexture(uint32_t width, uint32_t height, wgpu::TextureFormat format,
		TextureUsage usage, std::string_view label)
	{
		wgpu::TextureDescriptor desc{};
		desc.size = { width, height, 1 };
		desc.format = format;
		desc.usage = to_wgpu(usage);
		desc.mipLevelCount = 1;
		desc.sampleCount = 1;
		desc.dimension = wgpu::TextureDimension::e2D;
		desc.label = label.empty() ? nullptr : label.data();

		wgpu::Texture handle = device_.handle().CreateTexture(&desc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver texture creation failed!");
		}

		return Texture{ handle, format, width, height, usage, std::string(label) };
	}

	void Allocator::writeTexture(Texture& texture, const void* pixels, uint32_t width,
		uint32_t height, uint32_t bytesPerPixel)
	{
		wgpu::TexelCopyTextureInfo dst{};
		dst.texture = texture.handle();
		dst.mipLevel = 0;
		dst.origin = { 0, 0, 0 };
		dst.aspect = wgpu::TextureAspect::All;

		wgpu::TexelCopyBufferLayout src{};
		src.offset = 0;
		src.bytesPerRow = width * bytesPerPixel;
		src.rowsPerImage = height;

		wgpu::Extent3D size{};
		size.width = width;
		size.height = height;
		size.depthOrArrayLayers = 1;

		device_.queue().WriteTexture(&dst, pixels, width * height * bytesPerPixel,
			&src, &size);
	}

	Sampler Allocator::createSampler(const wgpu::AddressMode address,
		wgpu::FilterMode filter, const char* label)
	{
		// NOTE: Address mode is about how coordinates outside [0, 1] are handled
		// for example clamp to edge, repeat, mirror, etc.
		// Filter mode is about how sampling the texture when it is being
		// minified or magnified, for example nearest-neigbor, linear, etc.

		wgpu::SamplerDescriptor desc = {};
		desc.addressModeU = address;
		desc.addressModeV = address;
		desc.addressModeW = address;
		desc.magFilter = filter;
		desc.minFilter = filter;
		desc.label = label;

		wgpu::Sampler sampler = device_.handle().CreateSampler(&desc);
		return Sampler(sampler, label);
	}
}