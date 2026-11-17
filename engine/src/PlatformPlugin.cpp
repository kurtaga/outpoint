#include "engine/PlatformPlugin.hpp"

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

void PlatformPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PlatformPlugin, MainPlugin);
}

void PlatformPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Main, PreUpdate, poll_glfw_events);
}

} // namespace engine