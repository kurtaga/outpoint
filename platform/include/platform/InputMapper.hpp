#pragma once

#include <utility>

#include "core/InputCodes.hpp"

namespace platform
{
    class InputMapper
    {
    public:
        static core::Key mapKey(int glfwKey);
        static core::MouseButton mapMouseButton(int glfwMouseButton);
        static core::Action mapAction(int glfwAction);
    };
}
