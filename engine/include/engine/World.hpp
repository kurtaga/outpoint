#pragma once

#include <entt/entt.hpp>

namespace engine
{

class World
{
public:
	entt::registry& registry() { return registry_; }
	entt::dispatcher& dispatcher() { return dispatcher_; }

private:
	entt::registry registry_;
	entt::dispatcher dispatcher_;
};

}