#pragma once

#include "ui/UiPlugin.hpp"

namespace ui
{

// TODO: make dock space (more) configurable.
struct DockSpace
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

namespace widget
{

template<Widget WidgetType>
void build_docked(engine::Engine& engine)
{
	engine.addSystem<engine::Main, engine::PreUpdate>(
		&run_ui_window<WidgetType>)
		.label(std::string(engine::type::label<WidgetType>()))
		.template in<BuildSet>()
		.template in<DockBuildSet>();
}

} // namespace window

} // namespace ui