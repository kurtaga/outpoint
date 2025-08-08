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

        void initialize();
        void shutdown();

        void pollEvents();
        bool shouldClose() const;

        void bindCallbacks(const Callbacks& callbacks);
        void bindInputState(core::InputState* inputState);

        // Native handle access
        void* nativeWindowHandle();
        void* nativeDisplayHandle();

        // Getters
        uint32_t getWidth() const { return properties_.width; }
        uint32_t getHeight() const { return properties_.height; }
        const std::string& getTitle() const { return properties_.title; }

    private:
        GLFWwindow* glfwWindow_ = nullptr;

        Properties properties_;
        Callbacks callbacks_;

        core::InputState* inputState_ = nullptr;
    };
}
