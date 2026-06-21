#pragma once

#include <entt/entt.hpp>

#include "engine/StartupPhases.hpp"

namespace engine
{

class Engine;

// World tag.
struct Render
{
};

// Frame phase tags.
struct Extract
{
};

struct Prepare
{
};

struct Build
{
};

struct Queue
{
};

struct PreDraw
{
};

struct Draw
{
};

struct PostDraw
{
};

struct Present
{
};

// The render core: the render world, its phases, and the GPU device/caches.
// Headless-capable; window presentation lives in SurfacePlugin.
struct RenderPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
