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

	[[nodiscard]] std::vector<entt::organizer::vertex>& graph()
	{
		if (isDirty_)
		{
			graph_ = organizer_.graph();
			isDirty_ = false;
		}

		return graph_;
	}

private:
	entt::organizer organizer_;
	std::vector<entt::organizer::vertex> graph_;

	bool isDirty_ = false;
};

} // namespace engine