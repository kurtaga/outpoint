#pragma once

#include <iostream>
#include <stdexcept>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class DeviceContext
	{
	public:
		DeviceContext() = default;
		~DeviceContext() = default;

		void initialize(const wgpu::Instance& instance, const wgpu::Surface& surface);

		// Getters
		wgpu::Adapter getAdapter() const { return adapter_; }
		wgpu::Device getDevice() const { return device_; }
		wgpu::Queue getQueue() const { return queue_; }

	private:
		void requestAdapter(const wgpu::Instance& instance, const wgpu::Surface& surface);
		void requestDevice(const wgpu::Instance& instance);

		wgpu::Adapter adapter_;
		wgpu::Device device_;
		wgpu::Queue queue_;
	};
}