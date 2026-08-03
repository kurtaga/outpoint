#pragma once

#include "math/Rectangle.hpp"

namespace engine
{

class Engine;

struct Composite
{
	math::Rectangle<float> normalizedViewport{ 0.0f, 0.0f, 1.0f, 1.0f };
};

struct CompositeSet
{
};

struct CompositePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine