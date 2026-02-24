#pragma once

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

struct GlfwPlugin
{
	void build(Engine& engine)
	{
		engine.world<Main>().schedule<Input>().addSystem<&poll_glfw_events>();
	}
};

} // namespace engine