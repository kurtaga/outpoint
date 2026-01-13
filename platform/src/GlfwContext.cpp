#include "platform/GlfwContext.hpp"

#include <GLFW/glfw3.h>
#include <stdexcept>

namespace platform
{

// GLFW must be initialized exactly once with glfwInit()
// and terminated exactly once with glfwTerminate().
// However, we might create multiple Window objects over time,
// and each Window wants to ensure GLFW is initialized.
// So we use a reference counter:
// - first GlfwContext constructed calls glfwInit()
// - last GlfwContext destroyed calls glfwTerminate()
static int sRefCount = 0; // prepend "s" for static variables

GlfwContext::GlfwContext()
{
    if (sRefCount == 0)
    {
        // Initialize only once.
        if (!glfwInit())
        {
            // If initialization fails, we throw.
            throw std::runtime_error("Failed to initialize GLFW");
        }
    }

    // Increase the number of active "users" of GLFW.
    // This must happen after successful initialization.
    sRefCount++;
}

GlfwContext::~GlfwContext()
{
    // Decrease the number of active "users" of GLFW.
    // When the last user goes away, terminate GLFW.
    sRefCount--;

    if (sRefCount == 0)
    {
        // Terminate only once.
        glfwTerminate();
    }
}

} // namespace platform
