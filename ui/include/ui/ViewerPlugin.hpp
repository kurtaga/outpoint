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
	std::string title{};
	bool isOpen = true;
};

struct ViewerPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

} // namespace ui