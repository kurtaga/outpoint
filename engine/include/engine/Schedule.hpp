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

	const std::vector<entt::organizer::vertex>&
		buildGraph(entt::registry& registry);

private:
	entt::organizer organizer_;
	std::vector<entt::organizer::vertex> graph_;

	bool isDirty_ = true;
};

namespace schedule
{

void run_sequential(Schedule& schedule, entt::registry& registry);

} // namespace schedule


} // namespace engine