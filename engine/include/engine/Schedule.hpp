#pragma once

#include <vector>

#include <entt/entt.hpp>

namespace engine
{

class Schedule
{
public:
	template<auto Func>
	void addSystem(const char* label = nullptr)
	{
		organizer_.emplace<Func>(label);
		
		isDirty_ = true;
	}

	const std::vector<entt::organizer::vertex>& graph(entt::registry& registry)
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

private:
	entt::organizer organizer_;
	std::vector<entt::organizer::vertex> graph_;

	bool isDirty_ = true;
};

inline void run_sequential(Schedule& schedule, entt::registry& registry)
{
	for (const auto& vertex : schedule.graph(registry))
	{
		vertex.callback()(vertex.data(), registry);
	}
}

} // namespace engine