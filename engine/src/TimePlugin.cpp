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
	engine.world<Main>().registry().ctx().emplace<core::Timer>();

	engine.world<Main>().schedule<Input>().addSystem<&tick>();
}

} // namespace engine
