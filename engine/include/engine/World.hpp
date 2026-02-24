#pragma once

#include <unordered_map>

#include <entt/entt.hpp>

#include "engine/Stages.hpp"
#include "engine/Schedule.hpp"

#include <iostream>

namespace engine
{

class World
{
public:
	World()
	{
		registry_.ctx().emplace<entt::dispatcher>();

		schedules_[entt::type_hash<Extract>::value()] = {};
	}

	template<typename StageTag>
	void addSchedule()
	{
		if constexpr (StageTraits<StageTag>::once)
		{
			startupOrder_.push_back(entt::type_hash<StageTag>::value());
		}
		else
		{
			frameOrder_.push_back(entt::type_hash<StageTag>::value());
		}

		schedules_[entt::type_hash<StageTag>::value()] = {};
	}

	template<typename StageTag>
	Schedule& schedule()
	{
		return schedules_.at(entt::type_hash<StageTag>::value());
	}

	void runStartup()
	{
		for (auto id : startupOrder_)
		{
			for (auto& vertex : schedules_.at(id).graph())
			{
				vertex.callback()(vertex.data(), registry_);
			}
		}
	}

	void runExtract(entt::registry& sourceRegistry)
	{
		auto& graph =
			schedules_.at(entt::type_hash<Extract>::value()).graph();

		if (graph.empty())
		{
			return;
		}

		registry_.ctx().emplace<entt::registry*>(&sourceRegistry);

		for (auto& vertex : graph)
		{
			vertex.callback()(vertex.data(), registry_);
		}

		registry_.ctx().erase<entt::registry*>();
	}

	void runFrame()
	{
		for (auto id : frameOrder_)
		{
			for (auto& vertex : schedules_.at(id).graph())
			{
				vertex.callback()(vertex.data(), registry_);
			}
		}
	}

	entt::registry& registry()
	{
		return registry_;
	}

private:
	entt::registry registry_;

	std::vector<entt::id_type> startupOrder_;
	std::vector<entt::id_type> frameOrder_;
	
	std::unordered_map<entt::id_type, Schedule> schedules_;
};

}