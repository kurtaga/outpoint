#pragma once

#include <cstdint>

namespace engine
{

class Engine;

struct FrameCount
{
	std::uint64_t value = 0;
};

struct FramePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine