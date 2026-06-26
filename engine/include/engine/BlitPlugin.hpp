#pragma once

namespace engine
{

class Engine;

struct BlitPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine