#pragma once

#include <functional>

#include <entt/entt.hpp>

#include "engine/Schedule.hpp"

namespace engine
{

struct World; // forward declare

using ExtractFn = std::function<void(entt::registry&, entt::registry&)>;

using RunFn = std::function<void(World&)>;

namespace world
{

void default_runner(World& world);

} // namespace world

struct World
{
	entt::registry registry;

	entt::dense_map<entt::id_type, Schedule> schedules;

	std::vector<entt::id_type> startupOrder;
	std::vector<entt::id_type> order;
	bool hasStarted = false;

	ExtractFn extract;
    RunFn runner = world::default_runner;
};

} // namespace engine