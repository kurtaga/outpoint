#include "engine/GlfwPlugin.hpp"

#include "engine/Engine.hpp"
#include "platform/Glfw.hpp"

namespace engine
{

namespace // anonymous
{

void poll_glfw_events()
{
	platform::glfw::poll_events();
}

} // anonymous namespace


void GlfwPlugin::build(Engine& engine)
{
	engine.addSystem<Main, Input, &poll_glfw_events>();
}

} // namespace engine