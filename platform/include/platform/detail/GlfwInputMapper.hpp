#pragma once

#include "platform/InputState.hpp"

namespace platform
{

// Maps GLFW input codes to platform's input types.
class GlfwInputMapper
{
public:
    static Key mapKey(int glfwKey);

    static MouseButton mapMouseButton(int glfwButton);

    static Action mapAction(int glfwAction);
};

} // namespace platform
