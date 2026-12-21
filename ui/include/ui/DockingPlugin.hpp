#pragma once

#include "ui/UiPlugin.hpp"

namespace ui
{

// TODO: make dock space (more) configurable.
struct DockSpace
{
	bool isLocked = false;
	bool isTabBarVisible = true;

	unsigned int id = 0; // static cast to ImGuiID
};

struct Dockable
{
	std::string title{};

	bool isClosable = true;
	bool isOpen = true;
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
	engine
		.addSystem<engine::Main, engine::PreUpdate>(&build_widgets<WidgetType>)
		.label(std::string(engine::type::label<WidgetType>()))
		.template in<BuildSet>()
		.template in<DockBuildSet>();
}

} // namespace widget

} // namespace ui
