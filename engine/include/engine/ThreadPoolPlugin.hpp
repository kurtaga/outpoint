#pragma once

#include <thread>

namespace engine
{

class Engine;

struct ThreadPoolPlugin
{
	std::size_t threadCount = std::thread::hardware_concurrency();

	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
