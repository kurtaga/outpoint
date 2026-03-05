#pragma once

#include <thread>

namespace engine
{

class Engine;

struct ThreadPoolPlugin
{
	size_t threadCount = std::thread::hardware_concurrency();

	void build(Engine& engine);
};

} // namespace engine
