#include "engine/GlfwPlugin.hpp"

#include "platform/Glfw.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void poll_glfw_events(entt::registry& registry)
{
	platform::glfw::poll_events();
}

} // anonymous namespace


void GlfwPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Main, PreUpdate, poll_glfw_events);
}

} // namespace engine