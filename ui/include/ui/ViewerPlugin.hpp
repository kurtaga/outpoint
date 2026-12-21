#pragma once

#include <string>

#include <entt/entt.hpp>

namespace engine
{

class Engine;

} // namespace engine

namespace ui
{

struct Viewer
{
};

struct ViewerPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

} // namespace ui
