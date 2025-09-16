#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Texture.hpp"

namespace renderer
{
	class WgpuContext;

	class Allocator
	{
	public:
		Allocator(WgpuContext& wgpu, Device& device);
		~Allocator() = default;

		Buffer createBuffer(uint64_t size, wgpu::BufferUsage usage, const char* label = nullptr);
		// TODO: queue.WriteBuffer goes through implementation-managed staging path under the hood, thus
		// research manual staging for optimization.
		void writeBuffer(Buffer dst, const void* data, uint64_t size);
		void copyBuffer(Buffer src, Buffer dst);
		/*std::vector<uint8_t> readBuffer(Buffer src);*/

		template <typename T>
		void readBuffer(Buffer src, std::vector<T>& dst)
		{
			std::vector<uint8_t> raw;
			// If already mappable, skip staging and copy directly
			if (src.canRead())
			{
				raw = readMappedBuffer(src);
			}
			else
			{
				// Create a staging readback buffer on RAM
				Buffer staging = createBuffer(src.size(), wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead, "Staging");

				// Encode command to copy from VRAM to RAM
				copyBuffer(src, staging);

				// Now map the staging buffer to get data
				raw = readMappedBuffer(staging);
			}
			
			// Sanity check
			if (raw.size() % sizeof(T) != 0)
			{
				throw std::runtime_error("Buffer size is not divisible by element size");
			}

			// Copy into typed vector
			size_t count = raw.size() / sizeof(T);
			dst.resize(count);
			std::memcpy(dst.data(), raw.data(), raw.size());
		}

		Texture createTexture(uint32_t width, uint32_t height, wgpu::TextureFormat format,
			wgpu::TextureUsage usage, const char* label = "");

	private:
		std::vector<uint8_t> readMappedBuffer(Buffer mappedReadBuffer);

		wgpu::Instance& instance_;
		Device& device_;
	};
}