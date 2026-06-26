#include "engine/ThreadPoolPlugin.hpp"

#include "core/ThreadPool.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"

namespace engine
{

void ThreadPoolPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ThreadPoolPlugin, MainPlugin);
}

void ThreadPoolPlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx()
		.emplace<core::ThreadPool>(threadCount);
}

} // namespace engine