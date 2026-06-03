#include "engine/Schedule.hpp"

namespace engine
{

const std::vector<entt::organizer::vertex>&
	Schedule::buildGraph(entt::registry& registry)
{
	if (isDirty_)
	{
		graph_ = organizer_.graph();

		for (auto& vertex : graph_)
		{
			vertex.prepare(registry);
		}

		isDirty_ = false;
	}

	return graph_;
}

namespace schedule
{

void run_sequential(Schedule& schedule, entt::registry& registry)
{
	for (const auto& vertex : schedule.buildGraph(registry))
	{
		vertex.callback()(vertex.data(), registry);
	}
}

} // namespace schedule

} // namespace engine