#pragma once

#include "engine/Engine.hpp"
#include "platform/Glfw.hpp"

namespace engine
{

struct GlfwPlugin
{
	void build(Engine& engine)
	{
		engine.scheduler().addSystem<Stage::Input>([]()
			{
				platform::glfw::poll_events();
			});
	}
};

} // namespace engine