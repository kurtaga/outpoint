#pragma once

#include <entt/entt.hpp>

namespace ui
{

struct MenuBar
{
	void build(entt::registry& registry, entt::entity window);
};

} // namespace ui
