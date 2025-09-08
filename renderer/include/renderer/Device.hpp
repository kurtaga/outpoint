#pragma once

#include <iostream>
#include <stdexcept>

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"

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

	private:
		void requestAdapter(const Surface* surface);
		void requestDevice();

		wgpu::Adapter adapter_;
		wgpu::Device handle_;
		wgpu::Queue queue_;

		WgpuContext& wgpu_;
	};
}