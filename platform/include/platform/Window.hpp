#pragma once

#include <string>
#include <cstdint>
#include <functional>

struct GLFWwindow;
namespace core
{ 
    class InputState;
}

namespace platform
{
    class Window
    {
    public:
        struct Properties
        {
            uint32_t width;
            uint32_t height;
            std::string title;
        };

        struct Callbacks
        {
            std::function<void(uint32_t width, uint32_t height)> resize;
            // can add focus, minimize, etc.
        };

        Window(const Properties& props);
        ~Window();

        void init();
        void shutdown();

        void pollEvents();
        bool shouldClose() const;

        void bind(core::InputState* inputState);

        // Setters
        void title(const std::string& title);

        // Accessors

        // Native handle access
        void* hwnd();
        void* hinstance();

        // Getters
        GLFWwindow* glfw() { return glfwWindow_; }
        uint32_t width() const { return properties_.width; }
        uint32_t height() const { return properties_.height; }
        const std::string& title() const { return properties_.title; }

    private:
        GLFWwindow* glfwWindow_ = nullptr;

        Properties properties_;
        Callbacks callbacks_;

        core::InputState* inputState_ = nullptr;
    };
}
