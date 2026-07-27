#pragma once

#include <vector>
#include <string>
#include <string_view>

#include <entt/entt.hpp>

namespace engine
{

using RunFn = void (*)(entt::registry&);
using ConditionFn = bool (*)(entt::registry&);

struct System
{
	std::string label = "unlabeled";

	RunFn run = nullptr;

	std::vector<ConditionFn> conditions;
	std::vector<RunFn> afters;
	std::vector<RunFn> befores;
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

	SystemBuilder& label(std::string label)
	{
		system_.label = std::move(label);

		return *this;
	}

private:
	System& system_;
};

class Schedule
{
public:
	explicit Schedule(std::string label)
		: label_(std::move(label))
	{
	}

	SystemBuilder addSystem(RunFn run);

	void run(entt::registry& registry);

	std::string_view label() { return label_; }

private:
	void sort();

	std::string label_ = "unlabeled";
	std::vector<System> systems_;
	std::vector<std::size_t> sorted_;
	bool isDirty_ = true;
};

} // namespace engine