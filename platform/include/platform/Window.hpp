#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>
#include <span>

#include "platform/InputCodes.hpp"

// Forward declaration
struct GLFWwindow;

namespace platform
{

// Native handle abstraction (cross-platform)
struct NativeWindowHandle
{
#ifdef _WIN32
	void* hwnd = nullptr;
	void* hinstance = nullptr;
#elif defined(__APPLE__)
	// TODO
#elif defined(__linux__)
	// TODO
#elif defined(__EMSCRIPTEN__)
	// On web, the surface is created from a canvas selector, not a native handle.
#endif
};
struct ResizeEvent
{
    uint32_t width;
    uint32_t height;
};

struct FocusEvent
{
    bool focused;
};

struct HoverEvent
{
    bool hovered;
};

struct CloseEvent
{
};

struct KeyEvent
{
    Key key;
    Action action;
};

struct MouseButtonEvent
{
    MouseButton mouseButton;
    Action action;
};

struct MouseMoveEvent
{
    double x;
    double y;
};

struct ScrollEvent
{
    double dx;
    double dy;
};

using WindowEvent = std::variant<ResizeEvent, FocusEvent, HoverEvent,
    CloseEvent, KeyEvent, MouseButtonEvent, MouseMoveEvent, ScrollEvent>;

struct WindowDesc
{
    uint32_t width = 1280;
    uint32_t height = 720;

    std::string title = "";

    bool resizable = true;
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

    // Check if window should close
    [[nodiscard]] bool shouldClose() const noexcept;

    // Request window to close
    void requestClose() noexcept;

    // Set a new title.
    void retitle(std::string_view title);

    // Reset internal event buffer.
    // Call once per frame.
    void clearEvents() noexcept;

    // Accessors
    [[nodiscard]] float aspectRatio() const noexcept;
    [[nodiscard]] NativeWindowHandle nativeHandle() const noexcept;

    // Getters
    [[nodiscard]] uint32_t width() const noexcept
        { return width_; }
    [[nodiscard]] uint32_t height() const noexcept
        { return height_; }
    [[nodiscard]] std::pair<uint32_t, uint32_t> size() const noexcept
        { return { width_, height_ }; }
    [[nodiscard]] const std::string& title() const noexcept
        { return title_; }
    [[nodiscard]] std::span<const WindowEvent> events() const noexcept
        { return events_; }
   
private:
    void setupCallbacks();

    GLFWwindow* window_ = nullptr;

    // Actual runtime state (not descriptor).
    uint32_t width_ = 1280;
    uint32_t height_ = 720;
    std::string title_;

    std::vector<WindowEvent> events_;
};

} // namespace platform