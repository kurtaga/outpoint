#pragma once

#include <functional>

#include <entt/entt.hpp>

#include "engine/Schedule.hpp"

namespace engine
{

struct World; // forward declare

using ExtractFn = std::function<void(entt::registry&, entt::registry&)>;

using UpdateFn = std::function<void(World&)>;

namespace world
{

void default_update(World& world);

} // namespace world

struct World
{
	entt::registry registry;

	entt::dense_map<entt::id_type, Schedule> schedules;

	std::vector<entt::id_type> startupOrder;
	std::vector<entt::id_type> order;
	bool hasStarted = false;

	ExtractFn extract;
    UpdateFn update = world::default_update;
};

} // namespace engine