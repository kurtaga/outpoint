#pragma once

namespace engine
{

class Engine;

struct PlatformPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine