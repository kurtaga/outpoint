#pragma once

#include <entt/entt.hpp>

namespace ui
{

struct ComponentsWindow
{
	bool isOpen = true;

	void build(entt::registry& registry, entt::entity window);
};

} // namespace ui
