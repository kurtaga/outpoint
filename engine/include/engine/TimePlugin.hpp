#pragma once

#include "core/Timer.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct TimePlugin
{
	void build(Engine& engine)
	{
		engine.mainWorld.ctx().emplace<core::Timer>();

		engine.addSystem<Stage::Input>(
			[&]()
			{
				engine.mainWorld.ctx().get<core::Timer>().tickSeconds();
			}
		);
	}
};

} // namespace engine
