#pragma once

#include <entt/entt.hpp>

#include "engine/Schedule.hpp"

namespace engine
{

struct World
{
	entt::registry registry;

	// Phases.
	entt::dense_map<entt::id_type, Schedule> schedules;
	std::vector<entt::id_type> startupOrder;
	std::vector<entt::id_type> frameOrder;

	bool hasStarted = false;

	void update()
	{
		// Startup.
		if (!hasStarted)
		{
			for (entt::id_type phase : startupOrder)
			{
				schedules.at(phase).run(registry);
			}

			hasStarted = true;
		}

		// Frame.
		for (entt::id_type phase : frameOrder)
		{
			schedules.at(phase).run(registry);
		}
	}
};

} // namespace engine