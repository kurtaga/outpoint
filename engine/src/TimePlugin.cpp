#include "engine/TimePlugin.hpp"

#include "core/Time.hpp"

#include <iostream>

#include "engine/Engine.hpp"

namespace engine
{

namespace // anonymous
{

void tick(core::Time& time)
{
	time.tick();
}

} // anonymous namespace

void TimePlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx().emplace<core::Time>();

	engine.addSystem<Main, Input, &tick>();
}

} // namespace engine
