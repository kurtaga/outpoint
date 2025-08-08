#pragma once

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
	class WGPUContext
	{
	public:
		WGPUContext() = default;
		~WGPUContext() = default;

		void initialize();
		void createSurface(void* nativeWindowHandle, void* nativeDisplayHandle);

		// Getters
		wgpu::Instance getInstance() { return instance_; }
		wgpu::Surface getSurface() { return surface_; }

	private:
		wgpu::Instance instance_;
		wgpu::Surface surface_;
	};
}