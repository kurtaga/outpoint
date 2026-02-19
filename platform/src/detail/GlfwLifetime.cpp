#include "platform/detail/GlfwLifetime.hpp"

#include <GLFW/glfw3.h>
#include <mutex>
#include <stdexcept>

namespace platform::detail
{

// "s" prefix for static variables.
static std::mutex sMutex;
static int sRefCount = 0;

void glfw_acquire()
{
    std::lock_guard lock(sMutex);

    if (sRefCount == 0)
    {
        if (!glfwInit())
        {
            throw std::runtime_error("Failed to initialize GLFW");
        }
    }

    sRefCount++;
}

void glfw_release()
{
    std::lock_guard lock(sMutex);

    sRefCount--;

    if (sRefCount == 0)
    {
        glfwTerminate();
    }
}

} // namespace platform::detail
