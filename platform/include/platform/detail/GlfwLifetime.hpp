#pragma once

namespace platform::detail
{

// TODO: probably delete this file and move contents to Glfw.hpp.

// Reference-counted GLFW initialization.
// First acquire calls glfwInit(), last release calls glfwTerminate().
void glfw_acquire();

void glfw_release();

} // namespace platform::detail
