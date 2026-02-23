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

	template<Stage S>
	void runStage()
	{
		for (auto& system : systems[static_cast<size_t>(S)])
		{
			system();
		}
	}

	void run()
	{
		runStage<Stage::Startup>();

		systems[static_cast<size_t>(Stage::Startup)].clear();

		constexpr size_t first = static_cast<size_t>(Stage::Input);

		for (size_t i = first; i < StageCount; i++)
		{
			for (auto& system : systems[i])
			{
				system();
			}
		}
	}

private:
	std::array<std::vector<std::function<void()>>, StageCount> systems;
};

} // namespace engine