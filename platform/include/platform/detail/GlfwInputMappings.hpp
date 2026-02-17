#pragma once

#include "platform/InputState.hpp"

namespace platform::glfw
{
// Maps GLFW input codes to platform's input types.

Key map_key(int glfwKey);

MouseButton map_mouse_button(int glfwButton);

Action map_action(int glfwAction);

} // namespace platform::glfw
