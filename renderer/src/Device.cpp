#include "renderer/Device.hpp"

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"
#include "renderer/WgpuUtils.hpp"
#include "renderer/Surface.hpp"

namespace renderer
{
    Device::Device(WgpuContext& wgpu, const Surface* surface)
        : wgpu_(wgpu), pipelineCache_(*this), bindGroupCache_(*this)
    {
        requestAdapter(surface);
        requestDevice();
    }

	void Device::requestAdapter(const Surface* surface)
	{
        wgpu::RequestAdapterOptions options = {};
        options.compatibleSurface = surface ? surface->handle() : nullptr;

        adapter_ = wgpu_await<wgpu::Adapter, wgpu::RequestAdapterStatus>(
            wgpu_.instance(),
            [&](auto callback, void* state)
            {
                wgpu_.instance().RequestAdapter(
                    &options,
                    wgpu::CallbackMode::AllowProcessEvents,
                    callback,
                    state
                );
            });

        std::cout << "Got adapter" << std::endl;
	}

    void Device::requestDevice()
    {
        wgpu::Limits supported{};
        adapter_.GetLimits(&supported);

        // TODO: currently max out everything adapter allows
        wgpu::Limits requested = supported;

        wgpu::DeviceDescriptor descriptor = {};
        descriptor.requiredLimits = &requested;
        descriptor.SetUncapturedErrorCallback(
            [](const wgpu::Device& device, wgpu::ErrorType type, wgpu::StringView message)
            {
                std::cerr << "WebGPU Error (" << static_cast<int>(type) << "): " 
                    << (message.data ? message.data : "(No message)") 
                    << std::endl;

                std::abort();
            });

        handle_ = wgpu_await<wgpu::Device, wgpu::RequestDeviceStatus>(
            wgpu_.instance(),
            [&](auto callback, void* state)
            {
                adapter_.RequestDevice(
                    &descriptor,
                    wgpu::CallbackMode::AllowProcessEvents,
                    callback,
                    state
                );
            });

        queue_ = handle_.GetQueue();

        limits_.minUniformAlignment = requested.minUniformBufferOffsetAlignment;
        limits_.minStorageAlignment = requested.minStorageBufferOffsetAlignment;
        limits_.maxBufferSize = requested.maxBufferSize;

        std::cout << "Got device" << std::endl;
    }
}