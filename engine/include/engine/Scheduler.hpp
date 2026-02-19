#pragma once

#include <array>
#include <functional>

#include "engine/Stage.hpp"

namespace engine
{

class Scheduler
{
public:
	template<Stage S>
	void addSystem(std::function<void()> system)
	{
		systems[static_cast<size_t>(S)].push_back(std::move(system));
	}

	void runAll()
	{
		for (auto& stageSystems : systems)
		{
			for (auto& system : stageSystems)
			{
				system();
			}
		}
	}

	template<Stage S>
	void runStage()
	{
		for (auto& system : systems[static_cast<size_t>(S)])
		{
			system();
		}
	}

private:
	std::array<std::vector<std::function<void()>>, StageCount> systems;
};

} // namespace engine