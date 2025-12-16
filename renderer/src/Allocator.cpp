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

	Buffer Allocator::createBuffer(BufferDesc desc)
	{
		wgpu::BufferDescriptor wgpuDesc{};
		wgpuDesc.size = desc.size;
		wgpuDesc.usage = to_wgpu(desc.usage);
		wgpuDesc.mappedAtCreation = false; // false implies buffer is created in GPU-only memory (VRAM)
		wgpuDesc.label = desc.label.empty() ? desc.label.c_str() : nullptr;

		wgpu::Buffer handle = device_.handle().CreateBuffer(&wgpuDesc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver buffer creation failed!");
		}

		return Buffer{ handle, std::move(desc) };
	}
	

	void Allocator::writeBuffer(Buffer& dst, std::span<const std::byte> data)
	{
		writeBuffer(dst, 0, data);
	}

	void Allocator::writeBuffer(Buffer& dst, uint64_t offset, std::span<const std::byte> data)
	{
		// Goes through the staging RAM buffer first, 
		// then copied to VRAM device buffer under the hood or 
		// if a target buffer is already on RAM then it just writes there, 
		// basically takes care of everything under the hood
		device_.queue().WriteBuffer(dst.handle(), offset, data.data(), data.size_bytes()); // size in bytes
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

	Texture Allocator::createTexture(TextureDesc desc)
	{
		wgpu::TextureDescriptor wgpuDesc{};
		wgpuDesc.size = { desc.width, desc.height, desc.depth };
		wgpuDesc.format = desc.format;
		wgpuDesc.usage = to_wgpu(desc.usage);
		wgpuDesc.mipLevelCount = 1;
		wgpuDesc.sampleCount = 1;
		wgpuDesc.dimension = desc.dimension;
		wgpuDesc.label = desc.label.empty() ? nullptr : desc.label.c_str();

		wgpu::Texture handle = device_.handle().CreateTexture(&wgpuDesc);
		if (!handle)
		{
			throw std::runtime_error("WGPUDriver texture creation failed!");
		}

		return Texture{ handle, std::move(desc)};
	}

	// Currently has 3 constraints:
	// - writes full textures,
	// - mip level 0
	// - uncompressed formats
	void Allocator::writeTexture(Texture& texture, const void* data)
	{
		const uint32_t bpp = bytes_per_pixel(texture.format());
		const uint32_t bytesPerRow = texture.width() * bpp;
		const uint32_t totalSize = bytesPerRow * texture.height() * texture.depth();

		wgpu::TexelCopyTextureInfo dst{};
		dst.texture = texture.handle();
		dst.mipLevel = 0;
		dst.origin = { 0, 0, 0 };
		dst.aspect = wgpu::TextureAspect::All;

		wgpu::TexelCopyBufferLayout src{};
		src.offset = 0;
		src.bytesPerRow = bytesPerRow;
		src.rowsPerImage = texture.height();

		wgpu::Extent3D size{};
		size.width = texture.width();
		size.height = texture.height();
		size.depthOrArrayLayers = texture.depth();

		device_.queue().WriteTexture(
			&dst,
			data,
			totalSize,
			&src,
			&size
		);
	}

	Sampler Allocator::createSampler(SamplerDesc desc)
	{
		// NOTE: Address mode is about how coordinates outside [0, 1] are handled
		// for example clamp to edge, repeat, mirror, etc.
		// Filter mode is about how sampling the texture when it is being
		// minified or magnified, for example nearest-neigbor, linear, etc.

		wgpu::SamplerDescriptor wgpuDesc = {};
		wgpuDesc.addressModeU = desc.addressMode;
		wgpuDesc.addressModeV = desc.addressMode;
		wgpuDesc.addressModeW = desc.addressMode;
		wgpuDesc.magFilter = desc.filterMode;
		wgpuDesc.minFilter = desc.filterMode;
		wgpuDesc.label = desc.label.c_str();

		wgpu::Sampler sampler = device_.handle().CreateSampler(&wgpuDesc);

		return Sampler(sampler, std::move(desc));
	}
}