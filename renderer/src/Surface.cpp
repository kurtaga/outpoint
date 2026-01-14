#include "renderer/Surface.hpp"

#include <stdexcept>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

namespace renderer
{

Surface::Surface(wgpu::Instance& instance, WindowHandle window)
{
#ifdef _WIN32
    // hwnd: Windows handle to a window.
    // hinstance: Windows handle to the application instance.
    wgpu::SurfaceSourceWindowsHWND hwndDesc{};
    hwndDesc.hwnd = window.window;
    hwndDesc.hinstance = window.display;

    wgpu::SurfaceDescriptor desc{};
    desc.nextInChain = reinterpret_cast<wgpu::ChainedStruct*>(&hwndDesc);

    surface_ = instance.CreateSurface(&desc);
    if (!surface_)
    {
        throw std::runtime_error("Failed to create WebGPU surface");
    }
#else
    throw std::runtime_error("Unsupported platform");
#endif

    std::cout << "Created WebGPU surface (" << surface_.Get()
        << ") for window: " << window.window << std::endl;
}

} // namespace renderer
