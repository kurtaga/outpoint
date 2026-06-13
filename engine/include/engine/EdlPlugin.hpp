#pragma once

namespace engine
{

class Engine;

struct Edl
{
	float strength = 100.0f;
	float radiusPixels = 1.0f;
};

struct EdlPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine
