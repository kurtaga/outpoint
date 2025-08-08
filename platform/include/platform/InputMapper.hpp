#pragma once

#include <utility>

#include "core/Codes.hpp"

namespace platform
{
    class InputMapper
    {
    public:
        static core::codes::Key mapKey(int glfwKey);
        static core::codes::MouseButton mapMouseButton(int glfwMouseButton);
        static core::codes::Action mapAction(int glfwAction);
    };
}
