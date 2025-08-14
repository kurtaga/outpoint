#pragma once

#include <iostream>
#include <stdexcept>

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"

namespace renderer
{
	class GpuDevice
	{
	public:
		GpuDevice(WgpuContext& wgpu, const wgpu::Surface* surface);

		// Getters
		wgpu::Adapter& adapter() { return adapter_; }
		wgpu::Device& handle() { return handle_; }
		wgpu::Queue& queue() { return queue_; }

	private:
		void requestAdapter(const wgpu::Surface* surface);
		void requestDevice();

		wgpu::Adapter adapter_;
		wgpu::Device handle_;
		wgpu::Queue queue_;

		WgpuContext& wgpu_;
	};
}