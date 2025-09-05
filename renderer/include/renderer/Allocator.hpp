#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/Buffer.hpp"
#include "renderer/Texture.hpp"


// TODO: queue.WriteBuffer goes through implementation-managed staging path under the hood
// Research manual staging for optimization
// TODO: instance, queue, device are just small wrappers to gpu resources or something, they are ref-counted
// by dawn, so maybe better practice to pass them around not as references, but values
namespace renderer
{
	class WgpuContext;

	class Allocator
	{
	public:
		Allocator(WgpuContext& wgpu, wgpu::Device& device, wgpu::Queue& queue);
		~Allocator() = default;


		Buffer createBuffer(uint64_t size, wgpu::BufferUsage usage, const char* label = nullptr);
		void writeBuffer(Buffer dst, const void* data, uint64_t size);
		void copyBuffer(Buffer src, Buffer dst);
		std::vector<uint8_t> readBuffer(Buffer src);

		Texture createTexture(uint32_t width, uint32_t height, wgpu::TextureFormat format,
			wgpu::TextureUsage usage, const char* label = "");

	private:
		std::vector<uint8_t> readMappedBuffer(Buffer mappedReadBuffer);

		wgpu::Instance& instance_;
		wgpu::Device& device_;
		wgpu::Queue& queue_;
	};
}