#pragma once

#include "core/ThreadPool.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct ThreadPoolPlugin
{
	size_t threads = std::thread::hardware_concurrency();

	void build(Engine& engine)
	{
		engine.mainWorld.ctx().emplace<core::ThreadPool>(threads);
	}
};

} // namespace engine
