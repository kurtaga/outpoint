#pragma once

#include <string>

#include <entt/entt.hpp>
#include <tracy/Tracy.hpp>

#include "engine/Schedule.hpp"

namespace engine
{

struct World
{
	std::string label = "unlabeled";

	entt::registry registry;
	
	entt::dense_map<entt::id_type, Schedule> schedules;
	std::vector<entt::id_type> startupOrder;
	std::vector<entt::id_type> frameOrder;

	bool hasStarted = false;

	void update()
	{
		ZoneScoped;
		ZoneName(label.data(), label.size());

		// Startup.
		if (!hasStarted)
		{
			for (entt::id_type schedule : startupOrder)
			{
				schedules.at(schedule).run(registry);
			}

			hasStarted = true;
		}

		// Frame.
		for (entt::id_type schedule : frameOrder)
		{
			schedules.at(schedule).run(registry);
		}
	}
};

} // namespace engine