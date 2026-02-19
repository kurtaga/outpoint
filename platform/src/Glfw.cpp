#include "platform/Glfw.hpp"

#include <GLFW/glfw3.h>

namespace platform::glfw
{

void poll_events()
{
    glfwPollEvents();
}

} // namespace platform::glfw
