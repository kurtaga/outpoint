#include "engine/FramePlugin.hpp"

#include "core/Assert.hpp"
#include "core/Time.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void tick(entt::registry& registry)
{
	registry.ctx().get<core::Time>().tick();
	registry.ctx().get<Frame>().count++;
}

} // anonymous namespace

void FramePlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(FramePlugin, MainPlugin);
}

void FramePlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx().emplace<core::Time>();
	engine.registry<Main>().ctx().emplace<Frame>();

	OP_ADD_SYSTEM(Main, PreUpdate, tick);
}

} // namespace engine
