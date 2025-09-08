#pragma once

#include <stdexcept>
#include <iostream>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    class Surface {
    public:

        // Raw handle constructor
        explicit Surface(wgpu::Surface handle)
            : handle_(handle)
        {
            if (!handle_)
            {
                throw std::runtime_error("Invalid WebGPU surface handle");
            }
        }

        // Win32-specific constructor
        Surface(const wgpu::Instance& instance, void* hwnd, void* hinstance)
        {
            wgpu::SurfaceSourceWindowsHWND hwndDesc{};
            hwndDesc.hwnd = hwnd;
            hwndDesc.hinstance = hinstance;

            wgpu::SurfaceDescriptor surfaceDesc{};
            surfaceDesc.nextInChain = reinterpret_cast<wgpu::ChainedStruct*>(&hwndDesc);

            handle_ = instance.CreateSurface(&surfaceDesc);
            if (!handle_)
            {
                throw std::runtime_error("Failed to create WebGPU surface");
            }

            std::cout << "Created WebGPU surface (" << handle_.Get()
                << ") for HWND: " << hwnd << std::endl;
        }

        explicit operator bool() const { return static_cast<bool>(handle_); }

        // Getters
        wgpu::Surface& handle() { return handle_; }
        const wgpu::Surface& handle() const { return handle_; }

    private:
        wgpu::Surface handle_;
    };

}