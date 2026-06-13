#pragma once

#include "renderer/RenderGraph.hpp"

namespace engine
{

class Engine;

struct RenderGraphPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine