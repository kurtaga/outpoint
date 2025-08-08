#include "renderer/DeviceContext.hpp"

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    void DeviceContext::initialize(const wgpu::Instance& instance, const wgpu::Surface& surface)
    {
        requestAdapter(instance, surface);
        requestDevice(instance);
    }

	void DeviceContext::requestAdapter(const wgpu::Instance& instance, const wgpu::Surface& surface)
	{
        wgpu::RequestAdapterOptions options = {};
        options.compatibleSurface = surface;

        struct RequestData
        {
            wgpu::Adapter adapter;
            bool done = false;
        } requestData;

        auto callback = []
        (wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, const char* message, RequestData* requestData)
            {
                if (status == wgpu::RequestAdapterStatus::Success)
                {
                    requestData->adapter = adapter;
                }
                else
                {
                    throw std::runtime_error("Failed to request adapter: " + std::string(message));
                }
                requestData->done = true;
            };

        wgpu::Future future = instance.RequestAdapter(&options, wgpu::CallbackMode::AllowProcessEvents, callback, &requestData);

        while (!requestData.done)
        {
            instance.ProcessEvents();
        }

        assert(requestData.done);

        adapter_ = requestData.adapter;

        std::cout << "Got adapter." << std::endl;
	}

    void DeviceContext::requestDevice(const wgpu::Instance& instance)
    {
        wgpu::Limits supported{};
        adapter_.GetLimits(&supported);

        wgpu::Limits requested = supported; // max out everything adapter allows

        wgpu::DeviceDescriptor deviceDesc = {};
        deviceDesc.requiredLimits = &requested;
        deviceDesc.SetUncapturedErrorCallback([](
            const wgpu::Device& device, wgpu::ErrorType type, wgpu::StringView message)
            {
                std::cerr << "WebGPU Error (" << static_cast<int>(type) << ") in device: " << &device
                    << " : " << (message.data ? message.data : "(No message provided)") << std::endl;
            });

        struct RequestData {
            wgpu::Device device;
            bool done = false;
        } requestData;

        auto callback = []
        (wgpu::RequestDeviceStatus status, wgpu::Device device, const char* message, RequestData* requestData)
            {
                if (status == wgpu::RequestDeviceStatus::Success)
                {
                    requestData->device = device;
                }
                else
                {
                    throw std::runtime_error("Failed to request device: " + std::string(message));
                }
                requestData->done = true;
            };

        wgpu::Future future = adapter_.RequestDevice(&deviceDesc, wgpu::CallbackMode::AllowProcessEvents, callback, &requestData);

        while (!requestData.done)
        {
            instance.ProcessEvents();
        }

        assert(requestData.done);

        device_ = requestData.device;

        queue_ = device_.GetQueue();

        std::cout << "Got device." << std::endl;
    }
}