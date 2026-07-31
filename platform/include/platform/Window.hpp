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
#endif
};
struct ResizedEvent
{
    uint32_t width;
    uint32_t height;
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
    uint32_t width = 1280;
    uint32_t height = 720;

    std::string title = "";

    bool isResizable = true;
    bool isDecorated = true;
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

	[[nodiscard]] GLFWwindow* glfw() const { return window_; }

   
private:
    void setupCallbacks();

#ifdef __EMSCRIPTEN__
    // Size the canvas drawing buffer to fill the browser window (buffer = CSS
    // size * devicePixelRatio for crispness) and emit a ResizedEvent. Called at
    // startup and on every browser resize.
    void resizeToBrowser();
#endif

    GLFWwindow* window_ = nullptr;

    // Actual runtime state (not descriptor).
    uint32_t width_ = 1280;
    uint32_t height_ = 720;
    std::string title_;

    std::vector<WindowEvent> events_;
};

} // namespace platform