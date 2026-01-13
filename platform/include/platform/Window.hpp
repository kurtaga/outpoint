#pragma once

#include <cstdint>
#include <string>
#include <functional>

#include "platform/GlfwContext.hpp"
#include "platform/InputState.hpp"

// Forward declaration
struct GLFWwindow;

namespace platform
{

// Native handle abstraction (cross-platform)
#ifdef _WIN32
struct NativeWindowHandle
{
    void* hwnd;
    void* hinstance;
#elif defined(__APPLE__)
    // TODO
#elif defined(__linux__)
    // TODO
#endif
};

struct WindowDesc
{
    uint32_t width = 1280;
    uint32_t height = 720;
    std::string title = "";
    bool resizable = true;
};

struct WindowEvents
{
    std::function<void(uint32_t width, uint32_t height)> onResize;
    std::function<void(bool focused)> onFocus;
    std::function<void()> onClose;
};

class Window
{
public:
    explicit Window(const WindowDesc& desc);
    ~Window();

    // Non-copyable.
    Window(const Window& other) = delete;
    Window& operator=(const Window& other) = delete;

    // Moveable.
    Window(Window&& other) noexcept;
    Window& operator=(Window&& other) noexcept;

    // Frame lifecycle
    /// Call at start of frame, updates input state deltas.
    void beginFrame();

    /// Call after beginFrame(), processes pending window/input events.
    void pollEvents();

    /// Check if window should close
    [[nodiscard]] bool shouldClose() const noexcept;

    /// Request window to close
    void close() noexcept;

    // Setters
    void setEvents(WindowEvents events);
    void setTitle(std::string_view title);

    // Getters
    [[nodiscard]] uint32_t width() const noexcept;
    [[nodiscard]] uint32_t height() const noexcept;
    [[nodiscard]] std::pair<uint32_t, uint32_t> size() const noexcept;
    [[nodiscard]] float aspectRatio() const noexcept;
    [[nodiscard]] const std::string& title() const noexcept;
    [[nodiscard]] InputState& input() noexcept;
    [[nodiscard]] const InputState& input() const noexcept;
    // Native handles
    [[nodiscard]] NativeWindowHandle nativeHandle() const noexcept;
    [[nodiscard]] GLFWwindow* glfw() noexcept;


private:
    void setupCallbacks();

    GlfwContext context_; // must be first member
    GLFWwindow* window_ = nullptr;

    // Actual runtime state (not descriptor).
    uint32_t width_ = 1280;
    uint32_t height_ = 720;
    std::string title_;

    InputState input_;
    WindowEvents events_;
};

} // namespace platform