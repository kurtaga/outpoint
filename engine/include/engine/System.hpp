#pragma once

#include <string>
#include <vector>

#include <entt/entt.hpp>

#include "engine/Type.hpp"

namespace engine
{

using RunFn = void (*)(entt::registry&);
using ConditionFn = bool (*)(entt::registry&);

struct System
{
	std::string label = "unlabeled";

	RunFn run = nullptr;

	std::vector<ConditionFn> conditions;

	// A system can be in multiple sets
	// (e.g. it belongs to VisibilitySet and Tiles3dSet).
	std::vector<entt::id_type> inSets;
	std::vector<entt::id_type> afterSets;
	std::vector<entt::id_type> beforeSets;
};

class SystemBuilder
{
public:
	explicit SystemBuilder(System& system)
		: system_(system)
	{
	}

	SystemBuilder& runIf(ConditionFn condition)
	{
		system_.conditions.push_back(condition);

		return *this;
	}

	template<typename SetTag>
	SystemBuilder& in()
	{
		system_.inSets.push_back(type::id<SetTag>());

		return *this;
	}

	template<typename SetTag>
	SystemBuilder& after()
	{
		system_.afterSets.push_back(type::id<SetTag>());

		return *this;
	}

	template<typename SetTag>
	SystemBuilder& before()
	{
		system_.beforeSets.push_back(type::id<SetTag>());

		return *this;
	}

	SystemBuilder& label(std::string label)
	{
		system_.label = std::move(label);

		return *this;
	}

private:
	System& system_;
};

} // namespace engine
