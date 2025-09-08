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
		std::vector<uint8_t> readBuffer(Buffer src);

		Texture createTexture(uint32_t width, uint32_t height, wgpu::TextureFormat format,
			wgpu::TextureUsage usage, const char* label = "");

	private:
		std::vector<uint8_t> readMappedBuffer(Buffer mappedReadBuffer);

		wgpu::Instance& instance_;
		Device& device_;
	};
}