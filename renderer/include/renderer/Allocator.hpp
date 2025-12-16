#pragma once

#include <type_traits>
#include <span>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Texture.hpp"
#include "renderer/Sampler.hpp"

namespace renderer
{
	class WgpuContext;

	class Allocator
	{
	public:
		Allocator(WgpuContext& wgpu, Device& device);

		~Allocator() = default;

		Buffer createBuffer(BufferDesc desc);

		// TODO: queue.WriteBuffer goes through implementation-managed 
		// staging path under the hood, thus research manual staging for optimization.

		// Single value
		template <typename T>
			requires std::is_trivially_copyable_v<T>
		void writeBuffer(Buffer& dst, const T& value)
		{
			writeBuffer(dst, 0, std::as_bytes(std::span<const T>(&value, 1)));
		}

		void writeBuffer(Buffer& dst, std::span<const std::byte> data);
		void writeBuffer(Buffer& dst, uint64_t offset, std::span<const std::byte> data);


		void copyBuffer(Buffer& src, Buffer& dst);
		void copyBuffer(Buffer& src, uint64_t srcOffset, Buffer& dst,
			uint64_t dstOffset, uint64_t size);


		// Read into a single type
		template <typename T>
			//requires (!std::is_same_v<T, std::vector<typename T::value_type>>)
		void readBuffer(Buffer& src, T& dst, uint64_t offset, uint64_t size)
		{
			std::vector<T> raw;
			
			readBuffer(src, raw, offset, size);

			if (raw.size() != 1)
			{
				throw std::runtime_error("Expected exactly one element in buffer");
			}

			dst = raw[0];
		}

		// Read into a vector of types
		template <typename T>
		void readBuffer(Buffer& src, std::vector<T>& dst, uint64_t offset, uint64_t size)
		{
			std::vector<uint8_t> raw;
			// If already mappable, skip staging and copy directly
			if (src.canRead())
			{
				raw = readMappedBuffer(src, offset, size);
			}
			else
			{
				// Create a staging readback buffer on RAM
				Buffer staging = createBuffer(
					src.size(),
					BufferUsage::Readback,
					"Staging"
				);

				// Encode command to copy from VRAM to RAM
				copyBuffer(src, staging);

				// Now map the staging buffer to get data
				raw = readMappedBuffer(staging, offset, size);
			}
			
			// Sanity check
			if (raw.size() % sizeof(T) != 0)
			{
				throw std::runtime_error("Size is not divisible by element size");
			}

			// Copy into typed vector
			size_t count = raw.size() / sizeof(T);
			dst.resize(count);
			std::memcpy(dst.data(), raw.data(), raw.size());
		}

		Texture createTexture(TextureDesc desc);

		void writeTexture(Texture& texture, const void* data);

		Sampler createSampler(SamplerDesc desc);

	private:
		std::vector<uint8_t> readMappedBuffer(Buffer& mappedSrc, uint64_t offset,
			uint64_t size);

		wgpu::Instance& instance_;
		Device& device_;
	};
}