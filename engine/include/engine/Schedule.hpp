#pragma once

#include <vector>
#include <string_view>

#include <entt/entt.hpp>

namespace engine
{

using RunFn = void (*)(entt::registry&);
using ConditionFn = bool (*)(entt::registry&);

struct System
{
	RunFn run = nullptr;

	std::vector<ConditionFn> conditions;
	std::vector<RunFn> afters;
	std::vector<RunFn> befores;

	std::string_view label;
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

	SystemBuilder& after(RunFn run)
	{
		system_.afters.push_back(run);

		return *this;
	}

	SystemBuilder& before(RunFn run)
	{
		system_.befores.push_back(run);

		return *this;
	}

	SystemBuilder& label(std::string_view label)
	{
		system_.label = label;

		return *this;
	}

private:
	System& system_;
};

class Schedule
{
public:
	// TODO: Schedule should have a label (for debug logs).

	SystemBuilder addSystem(RunFn run);

	void run(entt::registry& registry);

private:
	void sort();

	std::vector<System> systems_;
	std::vector<std::size_t> sorted_;
	bool isDirty_ = true;
};

} // namespace engine