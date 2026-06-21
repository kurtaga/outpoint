#pragma once

namespace engine
{

class Engine;

struct TimePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
