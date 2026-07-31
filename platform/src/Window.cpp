#include "platform/Window.hpp"

#include <algorithm>
#include <utility>

#include "core/Assert.hpp"

#include <GLFW/glfw3.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#endif

#ifndef __EMSCRIPTEN__
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(__APPLE__)
// TODO
#elif defined(__linux__)
#define GLFW_EXPOSE_NATIVE_X11
#endif

#include <GLFW/glfw3native.h>
#endif // !__EMSCRIPTEN__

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
    glfwWindowHint(GLFW_DECORATED, descriptor.isDecorated
    	? GLFW_TRUE
    	: GLFW_FALSE);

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

#ifdef __EMSCRIPTEN__
    // Fill the browser window rather than the fixed descriptor size, and keep
    // tracking browser resizes through the same ResizedEvent path GLFW uses
    // natively (framebuffer callback -> ResizedEvent -> surface reconfigure).
    resizeToBrowser();
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this,
        /*useCapture=*/false,
        [](int, const EmscriptenUiEvent*, void* userData) -> EM_BOOL
        {
            static_cast<Window*>(userData)->resizeToBrowser();
            return EM_TRUE;
        });
#endif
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
#if defined(__EMSCRIPTEN__)
    // No native handle on the web.
    return NativeWindowHandle{};
#elif defined(_WIN32)
    return NativeWindowHandle{
        .hwnd = glfwGetWin32Window(window_),
        .hinstance = GetModuleHandle(nullptr)
    };
#elif defined(__APPLE__)
    // TODO
    return NativeWindowHandle{};
#elif defined(__linux__)
    return NativeWindowHandle{
        .display = glfwGetX11Display(),
        .window = glfwGetX11Window(window_)
    };
#endif
}

#ifdef __EMSCRIPTEN__
void Window::resizeToBrowser()
{
    const int width = std::max(1, EM_ASM_INT({ return window.innerWidth; }));
    const int height = std::max(1, EM_ASM_INT({ return window.innerHeight; }));

    // Resize THROUGH GLFW, not via emscripten_set_canvas_element_size: GLFW
    // must know the real size or it scales mouse coordinates against its stale
    // creation size and every UI click misses. glfwSetWindowSize updates GLFW's
    // size + the canvas together and fires the framebuffer-size callback, which
    // sets width_/height_ and emits ResizedEvent. Buffer stays 1:1 with the
    // display (no dpr), so input coordinates line up.
    glfwSetWindowSize(window_, width, height);

    // Make the displayed size fill the window, overriding any inline pixel size
    // the GLFW/emscripten port stamped on the canvas (beats the 100vw/100vh
    // stylesheet rule otherwise).
    EM_ASM({
        var canvas = document.getElementById('canvas');
        canvas.style.width = '100vw';
        canvas.style.height = '100vh';
    });
}
#endif // __EMSCRIPTEN__

void Window::setupCallbacks()
{
    glfwSetFramebufferSizeCallback(window_,
        [](GLFWwindow* glfwWindow, int newWidth, int newHeight)
        {
            Window* window =
                static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->width_ = static_cast<uint32_t>(newWidth);
            window->height_ = static_cast<uint32_t>(newHeight);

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
