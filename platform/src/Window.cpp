#include "platform/Window.hpp"

#include <utility>

#include "core/Assert.hpp"

#include <GLFW/glfw3.h>

#if defined(__EMSCRIPTEN__)
#include <GLFW/emscripten_glfw3.h>
#elif defined(_WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#elif defined(__APPLE__)
// TODO
#elif defined(__linux__)
#define GLFW_EXPOSE_NATIVE_X11
#include <GLFW/glfw3native.h>
#endif // __EMSCRIPTEN__

#include "platform/detail/GlfwInputMappings.hpp"
#include "platform/detail/GlfwLifetime.hpp"

namespace platform
{

Window::Window(const WindowDescriptor& descriptor)
    : width_(descriptor.width), height_(descriptor.height), title_(descriptor.title)
{
    // Glfw initialization is ref counted.
    detail::glfw_acquire();

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, descriptor.isResizable
    	? GLFW_TRUE
    	: GLFW_FALSE);

#if defined(__EMSCRIPTEN__)
    canvasSelector_ = descriptor.canvasSelector;
    emscripten::glfw3::SetNextWindowCanvasSelector(canvasSelector_.c_str());
#endif // __EMSCRIPTEN__

    window_ = glfwCreateWindow(
        static_cast<int>(width_),
        static_cast<int>(height_),
        title_.c_str(),
        nullptr,
        nullptr
    );

    OP_CHECK(window_ && "Failed to create GLFW window");

    glfwSetWindowUserPointer(window_, this);
    setupCallbacks();

#if defined(__EMSCRIPTEN__)
    emscripten::glfw3::MakeCanvasResizable(window_, "window");
#endif // __EMSCRIPTEN__

    // width_/height_ are framebuffer pixels (the resize callback writes them
    // from glfwSetFramebufferSizeCallback), but so far they held the requested
    // size, which differs from the framebuffer under HiDPI. Query after the
    // canvas has been sized, or this bakes in the pre-resize dimensions.
    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window_, &framebufferWidth, &framebufferHeight);
    width_ = static_cast<std::uint32_t>(framebufferWidth);
    height_ = static_cast<std::uint32_t>(framebufferHeight);
}

Window::~Window()
{
    if (window_)
    {
        glfwDestroyWindow(window_);
        window_ = nullptr;
        detail::glfw_release();
    }
}

Window::Window(Window&& other) noexcept
    : window_(other.window_), width_(other.width_),
    height_(other.height_), title_(std::move(other.title_))
#if defined(__EMSCRIPTEN__)
    , canvasSelector_(std::move(other.canvasSelector_))
#endif // __EMSCRIPTEN__
{
    other.window_ = nullptr;

    if (window_)
    {
        glfwSetWindowUserPointer(window_, this);
    }
}

Window& Window::operator=(Window&& other) noexcept
{
    if (this != &other)
    {
        if (window_)
        {
            glfwDestroyWindow(window_);
            detail::glfw_release();
        }

        window_ = other.window_;
        width_ = other.width_;
        height_ = other.height_;
        title_ = std::move(other.title_);
#if defined(__EMSCRIPTEN__)
        canvasSelector_ = std::move(other.canvasSelector_);
#endif // __EMSCRIPTEN__

        other.window_ = nullptr;

        if (window_)
        {
            glfwSetWindowUserPointer(window_, this);
        }
    }

    return *this;
}

bool Window::shouldClose() const noexcept
{
    return window_ && glfwWindowShouldClose(window_);
}

void Window::requestClose() noexcept
{
    glfwSetWindowShouldClose(window_, GLFW_TRUE);
}

void Window::retitle(std::string_view title)
{
    title_.assign(title.data(), title.size());

    glfwSetWindowTitle(window_, title_.c_str());
}

void Window::clearEvents() noexcept
{
    events_.clear();
}

bool Window::isMinimized() const noexcept
{
    return window_ &&
        glfwGetWindowAttrib(window_, GLFW_ICONIFIED) == GLFW_TRUE;
}

float Window::aspectRatio() const noexcept
{
    return height_ > 0 ?
        static_cast<float>(width_) / static_cast<float>(height_) : 1.0f;
}

NativeWindowHandle Window::nativeHandle() const noexcept
{
#ifdef _WIN32
    return NativeWindowHandle{
        .hwnd = glfwGetWin32Window(window_),
        .hinstance = GetModuleHandle(nullptr)
    };
#elif defined(__APPLE__)
    // TODO
    return NativeWindowHandle{};
#elif defined(__EMSCRIPTEN__)
    return NativeWindowHandle{ .canvasSelector = canvasSelector_.c_str() };
#elif defined(__linux__)
    return NativeWindowHandle{
        .display = glfwGetX11Display(),
        .window = glfwGetX11Window(window_)
    };
#endif // _WIN32
}

void Window::setupCallbacks()
{
    glfwSetFramebufferSizeCallback(window_,
        [](GLFWwindow* glfwWindow, int newWidth, int newHeight)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->width_ = static_cast<std::uint32_t>(newWidth);
            window->height_ = static_cast<std::uint32_t>(newHeight);

            window->events_.push_back(
                ResizedEvent{ window->width_, window->height_ });
        }
    );

    glfwSetWindowFocusCallback(window_,
        [](GLFWwindow* glfwWindow, int focused)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->events_.push_back(FocusedEvent{ focused == GLFW_TRUE });
        }
    );

    glfwSetCursorEnterCallback(window_,
        [](GLFWwindow* glfwWindow, int hovered)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->events_.push_back(HoveredEvent{ hovered == GLFW_TRUE });
        }
    );

    glfwSetWindowCloseCallback(window_,
        [](GLFWwindow* glfwWindow)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->events_.push_back(CloseRequestedEvent{});
        }
    );

    glfwSetKeyCallback(window_,
        [](GLFWwindow* glfwWindow, int glfwKey, int /*scancode*/,
            int glfwAction, int /*mods*/)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->events_.push_back(KeyEvent{
                glfw::map_key(glfwKey), glfw::map_action(glfwAction) });
        }
    );

    glfwSetMouseButtonCallback(window_,
        [](GLFWwindow* glfwWindow, int glfwButton,
            int glfwAction, int /*mods*/)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->events_.push_back(MouseButtonEvent{
                glfw::map_mouse_button(glfwButton),
                glfw::map_action(glfwAction)
                });
        }
    );

    glfwSetCursorPosCallback(window_,
        [](GLFWwindow* glfwWindow, double x, double y)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->events_.push_back(MouseMovedEvent{ x, y });
        }
    );

    glfwSetScrollCallback(window_,
        [](GLFWwindow* glfwWindow, double dx, double dy)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->events_.push_back(ScrolledEvent{ dx, dy });
        }
    );
}

} // namespace platform
