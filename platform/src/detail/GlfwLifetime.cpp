#include "platform/detail/GlfwLifetime.hpp"

#include <GLFW/glfw3.h>
#include <mutex>
#include <stdexcept>

namespace platform::detail
{

// Not capitalized as these are not constants.
static std::mutex mutex;
static int refCount = 0;

void glfw_acquire()
{
    std::lock_guard lock(mutex);

    if (refCount == 0)
    {
        if (!glfwInit())
        {
            throw std::runtime_error("Failed to initialize GLFW");
        }
    }

    refCount++;
}

void glfw_release()
{
    std::lock_guard lock(mutex);

    refCount--;

    if (refCount == 0)
    {
        glfwTerminate();
    }
}

} // namespace platform::detail