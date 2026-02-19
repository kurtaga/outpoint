#pragma once

#include "core/Timer.hpp"
#include "engine/Engine.hpp"

namespace engine
{

namespace // anonymous
{

void tick(World& main)
{
	main.registry().ctx().get<core::Timer>().tickSeconds();
}

} // anonymous namespace

struct TimePlugin
{
	void build(Engine& engine)
	{
		engine.main().registry().ctx().emplace<core::Timer>();

		engine.scheduler().addSystem<Stage::Input>([&engine]()
			{
				tick(engine.main());
			});
	}
};

} // namespace engine
