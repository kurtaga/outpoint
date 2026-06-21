#include "engine/TimePlugin.hpp"

#include "core/Assert.hpp"
#include "core/Time.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void tick(entt::registry& registry)
{
	registry.ctx().get<core::Time>().tick();
}

} // anonymous namespace

void TimePlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(TimePlugin, MainPlugin);
}

void TimePlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx().emplace<core::Time>();

	engine.addSystem<Main, PreStartup>(tick);
}

} // namespace engine
