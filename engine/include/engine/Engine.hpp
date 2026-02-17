#pragma once

#include <array>
#include <vector>
#include <functional>

#include <entt/entt.hpp>

#include "engine/Plugin.hpp"
#include "engine/Stage.hpp"

namespace engine
{

struct Engine
{
	entt::registry mainWorld;
	entt::registry renderWorld;

	entt::dispatcher dispatcher;

	std::array<std::vector<std::function<void()>>, StageCount> systems;

	template<Plugin P>
	Engine& addPlugin(P plugin)
	{
		plugin.build(*this);
		return *this;
	}

	template<Stage S>
	void addSystem(std::function<void()> system)
	{
		systems[static_cast<size_t>(S)].push_back(std::move(system));
	}

	template<Stage S>
	void runStage()
	{
		if constexpr (S == Stage::Extract)
		{
			renderWorld.clear();
		}

		for (auto& system : systems[static_cast<size_t>(S)])
		{
			system();
		}
	}
};

} // namespace engine
