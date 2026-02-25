#pragma once

#include "core/ThreadPool.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct ThreadPoolPlugin
{
	size_t threadCount = std::thread::hardware_concurrency();

	void build(Engine& engine)
	{
		engine.registry<Main>().ctx()
			.emplace<core::ThreadPool>(threadCount);
	}
};

} // namespace engine
