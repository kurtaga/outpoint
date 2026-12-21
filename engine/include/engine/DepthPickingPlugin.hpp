#pragma once

namespace engine
{

class Engine;

struct DepthPickingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
