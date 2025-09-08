#pragma once

#include <string>
#include <stdexcept>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class WgpuContext
	{
	public:
		WgpuContext();
		~WgpuContext() = default;

		// Getters
		wgpu::Instance& instance() { return instance_; }

	private:
		wgpu::Instance instance_;
	};
}