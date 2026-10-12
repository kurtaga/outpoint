#pragma once

#include <cstdint>

namespace engine
{

class Engine;

struct Frame
{
	std::uint64_t count = 0;
};



struct FramePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine