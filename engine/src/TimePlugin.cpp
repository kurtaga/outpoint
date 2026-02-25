#include "engine/TimePlugin.hpp"

#include "core/Timer.hpp"

#include <iostream>

namespace engine
{

namespace // anonymous
{

void tick(core::Timer& timer)
{
	timer.tick();
}

} // anonymous namespace

void TimePlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx().emplace<core::Timer>();

	engine.addSystem<Main, Input, &tick>();
}

} // namespace engine
