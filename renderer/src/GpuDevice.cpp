#include "renderer/GpuDevice.hpp"

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"

namespace renderer
{

    GpuDevice::GpuDevice(WgpuContext& wgpu, const wgpu::Surface* surface = nullptr)
        : wgpu_(wgpu)
    {
        requestAdapter(surface);
        requestDevice();
    }

	void GpuDevice::requestAdapter(const wgpu::Surface* surface)
	{
        wgpu::RequestAdapterOptions options = {};
        options.compatibleSurface = surface ? *surface : nullptr;

        adapter_ = WgpuContext::waitForAsync<wgpu::Adapter, wgpu::RequestAdapterStatus>(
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

        std::cout << "Got adapter." << std::endl;
	}

    void GpuDevice::requestDevice()
    {
        wgpu::Limits supported{};
        adapter_.GetLimits(&supported);

        wgpu::Limits requested = supported; // max out everything adapter allows

        wgpu::DeviceDescriptor descriptor = {};
        descriptor.requiredLimits = &requested;
        descriptor.SetUncapturedErrorCallback([](
            const wgpu::Device& device, wgpu::ErrorType type, wgpu::StringView message)
            {
                std::cerr << "WebGPU Error (" << static_cast<int>(type) << ") in device: " << &device
                    << " : " << (message.data ? message.data : "(No message provided)") << std::endl;
            });

        handle_ = WgpuContext::waitForAsync<wgpu::Device, wgpu::RequestDeviceStatus>(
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

        std::cout << "Got device." << std::endl;
    }
}