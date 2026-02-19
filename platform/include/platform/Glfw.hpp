#pragma once

namespace platform::glfw
{

// Poll GLFW events for all windows.
// Must be called once per frame.
void poll_events();

} // namespace platform::glfw
