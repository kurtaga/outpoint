#pragma once

#include <entt/entt.hpp>

namespace ui
{

struct Scene
{
	void build(entt::registry& registry, entt::entity window);
};

} // namespace ui