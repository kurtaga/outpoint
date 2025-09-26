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

	class Device
	{
	public:
		// Device does not have to be tied to a window (surface = nullptr)
		Device(WgpuContext& wgpu, const Surface* surface = nullptr);

		// Getters
		wgpu::Device& handle() { return handle_; }
		const wgpu::Device& handle() const { return handle_; }
		wgpu::Queue& queue() { return queue_; }
		PipelineCache& pipelineCache() { return pipelineCache_; }
		BindGroupCache& bindGroupCache() { return bindGroupCache_; }

	private:
		void requestAdapter(const Surface* surface);
		void requestDevice();

		wgpu::Adapter adapter_;
		wgpu::Device handle_;
		wgpu::Queue queue_;

		PipelineCache pipelineCache_;
		BindGroupCache bindGroupCache_;

		WgpuContext& wgpu_;
	};
}