#include "engine/ThreadPoolPlugin.hpp"

#include "core/ThreadPool.hpp"
#include "engine/Engine.hpp"

namespace engine
{

void ThreadPoolPlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx()
		.emplace<core::ThreadPool>(threadCount);
}

} // namespace engine
