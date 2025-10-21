#include "platform/Window.hpp"

#include <stdexcept>

#include <GLFW/glfw3.h>

// TODO: centralize platform detection and includes?
#if defined(_WIN32) || defined(_WIN64)
    #define GLFW_EXPOSE_NATIVE_WIN32
#endif

#include <GLFW/glfw3native.h>

#include "core/InputCodes.hpp"
#include "core/InputState.hpp"
#include "platform/InputMapper.hpp"

namespace platform
{
	Window::Window(const Properties& props)
		: properties_(props)
	{
    }

	Window::~Window()
	{
		shutdown();
	}

	void Window::init()
	{
		if (!glfwInit())
		{
			throw std::runtime_error("Failed to initialize GLFW");
		}

		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

		glfwWindow_ = glfwCreateWindow(
			properties_.width,
			properties_.height,
			properties_.title.c_str(),
			nullptr,
			nullptr
		);

		if (!glfwWindow_)
		{
			glfwTerminate();
			throw std::runtime_error("Failed to create GLFW window");
		}

		glfwSetWindowUserPointer(glfwWindow_, this);

        glfwSetFramebufferSizeCallback(glfwWindow_,
            [](GLFWwindow* glfwWindow, int width, int height)
            {
                Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

                window->properties_.width = width;
                window->properties_.height = height;

                if (window->callbacks_.resize)
                {
                    window->callbacks_.resize(width, height);
                }
            }
        );

        glfwSetKeyCallback(glfwWindow_,
            [](GLFWwindow* glfwWindow, int glfwKey, int glfwScancode, int glfwAction, int glfwMods)
            {
                Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

                if (!window->inputState_)
                {
                    return;
                }

				core::Key key = InputMapper::mapKey(glfwKey);
				core::Action action = InputMapper::mapAction(glfwAction);
                
                window->inputState_->onKeyEvent(key, action);
            }
        );

        glfwSetMouseButtonCallback(glfwWindow_,
            [](GLFWwindow* glfwWindow, int glfwMouseButton, int glfwAction, int mglfwModsods)
            {
                Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

                if (!window->inputState_)
                {
                    return;
                }

                core::MouseButton mouseButton = platform::InputMapper::mapMouseButton(glfwMouseButton);
                core::Action action = InputMapper::mapAction(glfwAction);
                
                window->inputState_->onPointerButtonEvent(mouseButton, action);
            }
        );

        glfwSetCursorPosCallback(glfwWindow_,
            [](GLFWwindow* glfwWindow, double x, double y)
            {
                Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

                if (!window->inputState_)
                {
                    return;
                }
                
				window->inputState_->onPointerMoveEvent(x, y);
            }
        );

        glfwSetScrollCallback(glfwWindow_,
            [](GLFWwindow* glfwWindow, double dx, double dy)
            {
                Window* window = static_cast<Window*>(glfwGetWindowUserPointer(glfwWindow));

                if (!window->inputState_)
                {
                    return;
                }

                window->inputState_->onScrollEvent(dx, dy);
            }
        );
	}

    void Window::shutdown()
    {
        if (glfwWindow_)
        {
            glfwDestroyWindow(glfwWindow_);
            glfwWindow_ = nullptr;
        }

        glfwTerminate();
    }

	void Window::pollEvents()
	{
		glfwPollEvents();
	}

    bool Window::shouldClose() const
    {
        return glfwWindowShouldClose(glfwWindow_);
    }

    void Window::bind(core::InputState& inputState)
    {
        inputState_ = &inputState;
    }

    void Window::title(const std::string& title)
    {
        properties_.title = title;
        glfwSetWindowTitle(glfwWindow_, title.c_str());
    }

    void* Window::hwnd()
    {
        return glfwGetWin32Window(glfwWindow_);
	}

    void* Window::hinstance()
    {
        return GetModuleHandle(nullptr);
	}
}