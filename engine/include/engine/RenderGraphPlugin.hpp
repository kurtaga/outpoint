#pragma once

#include "renderer/RenderGraph.hpp"

namespace engine
{

class Engine;

struct RenderGraphColorTarget
{
	renderer::RenderGraphResource resource;
};

struct RenderGraphDepthTarget
{
	renderer::RenderGraphResource resource;
};
 
struct RenderGraphPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine