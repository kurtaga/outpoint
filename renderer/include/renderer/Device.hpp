#pragma once

#include <iostream>
#include <stdexcept>

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"
#include "renderer/PipelineCache.hpp"
#include "renderer/BindGroupCache.hpp"

namespace renderer
{
	class Surface;

	struct DeviceLimits
	{
		// Minimum alignment(in bytes) required when binding a subrange of a
		// uniform/storage buffer (e.g., bindGroupEntry.offset). 
		// While this technically applies to binding offsets, in practice any 
		// buffer intended for uniform suballocation should also start on at least 
		// this alignment so that all internal subranges can meet the requirement.
		uint64_t minUniformAlignment;
		uint64_t minStorageAlignment;

		// Maximum allowed buffer size that can be created on this device.
		uint64_t maxBufferSize;
	};

	class Device
	{
	public:
		// Device does not have to be tied to a window (surface = nullptr)
		Device(WgpuContext& wgpu, const Surface* surface = nullptr);

		// Getters
		wgpu::Device& handle() { return handle_; }
		const wgpu::Device& handle() const { return handle_; }
		wgpu::Queue& queue() { return queue_; }
		const DeviceLimits& limits() const { return limits_; }
		PipelineCache& pipelineCache() { return pipelineCache_; }
		BindGroupCache& bindGroupCache() { return bindGroupCache_; }

	private:
		void requestAdapter(const Surface* surface);
		void requestDevice();

		wgpu::Adapter adapter_;
		wgpu::Device handle_;
		wgpu::Queue queue_;

		DeviceLimits limits_;

		PipelineCache pipelineCache_;
		BindGroupCache bindGroupCache_;

		WgpuContext& wgpu_;
	};
}