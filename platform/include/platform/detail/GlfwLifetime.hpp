#pragma once

namespace platform::detail
{

// Reference-counted GLFW initialization.
// First acquire calls glfwInit(), last release calls glfwTerminate().
void glfw_acquire();

void glfw_release();

} // namespace platform::detail
