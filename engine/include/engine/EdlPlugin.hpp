#pragma once

namespace engine
{

class Engine;

// Add this component to a camera entity
// to enable EDL for that camera's view.
struct EdlParameters
{
	float strength = 50.0f;
	float radiusPixels = 1.0f; // TODO: rename to halfExtent?
};

struct EdlPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
