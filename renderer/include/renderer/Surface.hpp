#pragma once

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

struct WindowHandle
{
    void* window;
    void* display;
};

class Surface
{
public:
    Surface(wgpu::Instance& instance, WindowHandle window);
    ~Surface() = default;

    // Non-copyable.
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;

    // Moveable.
    Surface(Surface&&) noexcept = default;
    Surface& operator=(Surface&&) noexcept = default;

    [[nodiscard]] bool isValid() const noexcept { return static_cast<bool>(surface_); }
    [[nodiscard]] explicit operator bool() const noexcept { return isValid(); }

    [[nodiscard]] wgpu::Surface& handle() noexcept { return surface_; }
    [[nodiscard]] const wgpu::Surface& handle() const noexcept { return surface_; }

private:
    wgpu::Surface surface_;
};

} // namespace renderer
