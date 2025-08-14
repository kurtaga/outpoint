#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/GpuBuffer.hpp"


// TODO: queue.WriteBuffer goes through implementation-managed staging path under the hood
// Research manual staging for optimization
// TODO: instance, queue, device are just small wrappers to gpu resources or something, they are ref-counted
// by dawn, so maybe better practice to pass them around not as references, but values
namespace renderer
{
	class WgpuContext;

	class GpuAllocator
	{
	public:
		GpuAllocator(WgpuContext& wgpu, wgpu::Device& device, wgpu::Queue& queue);
		~GpuAllocator() = default;


		GpuBuffer createBuffer(uint64_t size, wgpu::BufferUsage usage, const char* label = nullptr);

		void writeBuffer(GpuBuffer dst, const void* data, uint64_t size);

		void copyBuffer(GpuBuffer src, GpuBuffer dst);

		std::vector<uint8_t> readMappedBuffer(GpuBuffer mappedReadBuffer);

		std::vector<uint8_t> readBuffer(GpuBuffer src);

	private:
		wgpu::Instance& instance_;
		wgpu::Device& device_;
		wgpu::Queue& queue_;
	};
}