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
    void* hwnd;
    void* hinstance;
#elif defined(__APPLE__)
    // TODO
#elif defined(__linux__)
    void* display;
    unsigned long window;
#elif defined(__EMSCRIPTEN__)
	const char* canvasSelector;
#endif // _WIN32
};
struct ResizedEvent
{
    std::uint32_t width;
    std::uint32_t height;
};

struct FocusedEvent
{
    bool focused;
};

struct HoveredEvent
{
    bool hovered;
};

struct CloseRequestedEvent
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

struct MouseMovedEvent
{
    double x;
    double y;
};

// Avoid "
struct ScrolledEvent
{
    double dx;
    double dy;
};

using WindowEvent = std::variant<ResizedEvent, FocusedEvent, HoveredEvent,
    CloseRequestedEvent, KeyEvent, MouseButtonEvent, MouseMovedEvent,
	ScrolledEvent>;

struct WindowDescriptor
{
    std::uint32_t width = 1280;
    std::uint32_t height = 720;

    std::string title = "";

    bool isResizable = true;

#if defined(__EMSCRIPTEN__)
    std::string canvasSelector = "#canvas";
#endif // __EMSCRIPTEN__
};

class Window
{
public:
    explicit Window(const WindowDescriptor& descriptor);
    ~Window();

    // Non-copyable.
    Window(const Window& other) = delete;
    Window& operator=(const Window& other) = delete;

    // Moveable.
    Window(Window&& other) noexcept;
    Window& operator=(Window&& other) noexcept;

    // Check if window should close.
    [[nodiscard]] bool shouldClose() const noexcept;

    // Request window to close.
    void requestClose() noexcept;

    // Set a new title.
    void retitle(std::string_view title);

    // Reset internal event buffer.
    // Call once per frame.
    void clearEvents() noexcept;

	[[nodiscard]] bool isMinimized() const noexcept;

	[[nodiscard]] float aspectRatio() const noexcept;

	[[nodiscard]] NativeWindowHandle nativeHandle() const noexcept;

    // Getters.
    [[nodiscard]] std::uint32_t width() const noexcept
        { return width_; }
    [[nodiscard]] std::uint32_t height() const noexcept
        { return height_; }
    [[nodiscard]] std::pair<std::uint32_t, std::uint32_t> size() const noexcept
        { return { width_, height_ }; }
    [[nodiscard]] const std::string& title() const noexcept
        { return title_; }
    [[nodiscard]] std::span<const WindowEvent> events() const noexcept
        { return events_; }
    [[nodiscard]] GLFWwindow* glfw() const { return window_;};

private:
    void setupCallbacks();

    GLFWwindow* window_ = nullptr;

    // Actual runtime state (not descriptor).
    std::uint32_t width_ = 1280;
    std::uint32_t height_ = 720;
    std::string title_;

#if defined(__EMSCRIPTEN__)
    std::string canvasSelector_;
#endif // __EMSCRIPTEN__

    std::vector<WindowEvent> events_;
};

} // namespace platform