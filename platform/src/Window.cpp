#include "platform/Window.hpp"

#include <stdexcept>
#include <utility>

#include <GLFW/glfw3.h>

#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#endif

#include <GLFW/glfw3native.h>

#include "platform/detail/GlfwInputMapper.hpp"

namespace platform
{

Window::Window(const WindowDesc& desc)
    : width_(desc.width)
    , height_(desc.height)
    , title_(desc.title)
{
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, desc.resizable ? GLFW_TRUE : GLFW_FALSE);

    window_ = glfwCreateWindow(
        static_cast<int>(width_),
        static_cast<int>(height_),
        title_.c_str(),
        nullptr,
        nullptr
    );

    if (!window_)
    {
        throw std::runtime_error("Failed to create GLFW window");
    }

    glfwSetWindowUserPointer(window_, this);
    setupCallbacks();
}

Window::~Window()
{
    if (window_)
    {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
}

Window::Window(Window&& other) noexcept
    : context_(std::move(other.context_))
    , window_(other.window_)
    , width_(other.width_)
    , height_(other.height_)
    , title_(std::move(other.title_))
    , input_(std::move(other.input_))
    , events_(std::move(other.events_))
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
        }

        context_ = std::move(other.context_);
        window_ = other.window_;
        width_ = other.width_;
        height_ = other.height_;
        title_ = std::move(other.title_);
        input_ = std::move(other.input_);
        events_ = std::move(other.events_);

        other.window_ = nullptr;

        if (window_)
        {
            glfwSetWindowUserPointer(window_, this);
        }
    }

    return *this;
}

void Window::beginFrame()
{
    input_.beginFrame();
}

void Window::pollEvents()
{
    glfwPollEvents();
}

bool Window::shouldClose() const noexcept
{
    return window_ && glfwWindowShouldClose(window_);
}

void Window::close() noexcept
{
    glfwSetWindowShouldClose(window_, GLFW_TRUE);
}

void Window::setEvents(WindowEvents events)
{
    events_ = std::move(events);
}

void Window::setTitle(std::string_view title)
{
    title_.assign(title.data(), title.size());

    glfwSetWindowTitle(window_, title_.c_str());
}

uint32_t Window::width() const noexcept
{
    return width_;
}

uint32_t Window::height() const noexcept
{
    return height_;
}

std::pair<uint32_t, uint32_t> Window::size() const noexcept
{
    return { width_, height_ };
}

float Window::aspectRatio() const noexcept
{
    return height_ > 0 ? static_cast<float>(width_) / static_cast<float>(height_) : 1.0f;
}

const std::string& Window::title() const noexcept
{
    return title_;
}

InputState& Window::input() noexcept
{
    return input_;
}

const InputState& Window::input() const noexcept
{
    return input_;
}

NativeWindowHandle Window::nativeHandle() const noexcept
{
#ifdef _WIN32
    return NativeWindowHandle{
        .hwnd = glfwGetWin32Window(window_),
        .hinstance = GetModuleHandle(nullptr)
    };
#else
    // TODO
    return NativeWindowHandle{};
#endif
}

GLFWwindow* Window::glfw() noexcept
{
    return window_;
}

void Window::setupCallbacks()
{
    glfwSetFramebufferSizeCallback(window_,
        [](GLFWwindow* glfwWindow, int newWidth, int newHeight)
        {
            Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            window->width_ = static_cast<uint32_t>(newWidth);
            window->height_ = static_cast<uint32_t>(newHeight);

            if (window->events_.onResize)
            {
                window->events_.onResize(window->width_, window->height_);
            }
        }
    );

    glfwSetWindowFocusCallback(window_,
        [](GLFWwindow* glfwWindow, int focused)
        {
            Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            if (window->events_.onFocus)
            {
                window->events_.onFocus(focused == GLFW_TRUE);
            }
        }
    );

    glfwSetWindowCloseCallback(window_,
        [](GLFWwindow* glfwWindow)
        {
            Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            if (window->events_.onClose)
            {
                window->events_.onClose();
            }
        }
    );

    glfwSetKeyCallback(window_,
        [](GLFWwindow* glfwWindow, int glfwKey, int /*scancode*/, int glfwAction, int /*mods*/)
        {
            Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            Key key = GlfwInputMapper::mapKey(glfwKey);
            Action action = GlfwInputMapper::mapAction(glfwAction);

            if (action == Action::Press)
            {
                window->input_.keyboard().setKey(key, true);
            }
            else if (action == Action::Release)
            {
                window->input_.keyboard().setKey(key, false);
            }
            // Action::Repeat - key stays down, no state change needed
        }
    );

    glfwSetMouseButtonCallback(window_,
        [](GLFWwindow* glfwWindow, int glfwButton, int glfwAction, int /*mods*/)
        {
            Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

            MouseButton button = GlfwInputMapper::mapMouseButton(glfwButton);
            Action action = GlfwInputMapper::mapAction(glfwAction);

            if (action == Action::Press)
            {
                window->input_.pointer().setButton(button, true);
            }
            else if (action == Action::Release)
            {
                window->input_.pointer().setButton(button, false);
            }
        }
    );

    glfwSetCursorPosCallback(window_,
        [](GLFWwindow* glfwWindow, double x, double y)
        {
            Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));
            window->input_.pointer().setPosition(x, y);
        }
    );

    glfwSetScrollCallback(window_,
        [](GLFWwindow* glfwWindow, double dx, double dy)
        {
            Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));
            window->input_.pointer().addScroll(dx, dy);
        }
    );
}

} // namespace platform
