#pragma once

namespace engine
{

class Engine;

struct HelloTrianglePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine