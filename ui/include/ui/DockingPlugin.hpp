#pragma once

#include "ui/UiPlugin.hpp"

namespace ui
{

// TODO: make dockspace (more) configurable.
struct Dockspace
{
	unsigned int id = 0; // static casted to ImGuiID
};

struct DockBuildSet
{
};

struct DockingPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

namespace window
{

template<UiWindow WindowType>
void build_docked(engine::Engine& engine)
{
	engine.addSystem<engine::Main, engine::PreUpdate>(
		&run_ui_window<WindowType>)
		.label(std::string(engine::type::label<WindowType>()))
		.template in<BuildSet>()
		.template in<DockBuildSet>();
}

} // namespace window

} // namespace ui