#pragma once

namespace platform
{

class GlfwContext
{
public:
    GlfwContext();
    ~GlfwContext();

    // Non-copyable.
    GlfwContext(const GlfwContext& other) = delete;
    GlfwContext& operator=(const GlfwContext& other) = delete;

    // Moveable.
    GlfwContext(GlfwContext&& other) noexcept = default;
    GlfwContext& operator=(GlfwContext&& other) noexcept = default;
};

} // namespace platform
