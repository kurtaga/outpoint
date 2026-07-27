#include "engine/Schedule.hpp"

#include <algorithm>
#include <unordered_map>

#include <tracy/Tracy.hpp>

#include "core/Assert.hpp"
#include "core/Log.hpp"

namespace engine
{

SystemBuilder Schedule::addSystem(RunFn run)
{
	isDirty_ = true;

	System& system = systems_.emplace_back(System{
		.run = run
	});

	return SystemBuilder{ system };
}

void Schedule::run(entt::registry& registry)
{
	ZoneScoped;
	ZoneName(label_.data(), label_.size());

	if (isDirty_)
	{
		sort();
		isDirty_ = false;
	}

	for (std::size_t index : sorted_)
	{
		const System& system = systems_[index];

		bool canRun = true;
		for (ConditionFn condition : system.conditions)
		{
			if (!condition(registry))
			{
				canRun = false;
				break;
			}
		}

		if (canRun)
		{
			ZoneScoped;
			ZoneName(system.label.data(), system.label.size());

			system.run(registry);
		}
	}
}

void Schedule::sort()
{
	std::unordered_map<RunFn, std::size_t> indexOf;
	for (std::size_t i = 0; i < systems_.size(); i++)
	{
		indexOf[systems_[i].run] = i;
	}

	// NOTE: adjacency list, not adjacency matrix.
	std::vector<std::vector<std::size_t>> adjacency(systems_.size());
	std::vector<int> indegree(systems_.size(), 0);

	auto edge = [&](const std::size_t from, const std::size_t to)
	{
		adjacency[from].push_back(to);
		indegree[to]++;
	};

	for (std::size_t i = 0; i < systems_.size(); i++)
	{
		for (RunFn after : systems_[i].afters)
		{
			auto it = indexOf.find(after);

			OP_CHECK(it != indexOf.end() &&
				"After system not in this schedule");

			edge(it->second, i); // "after" runs before i
		}

		for (RunFn before : systems_[i].befores)
		{
			auto it = indexOf.find(before);

			OP_CHECK(it != indexOf.end() &&
				"Before system not in this schedule");

			edge(i, it->second); // i runs before "before"
		}
	}

	std::vector<std::size_t> ready;
	for (std::size_t i = 0; i < systems_.size(); i++)
	{
		if (indegree[i] == 0)
		{
			ready.push_back(i);
		}
	}

	sorted_.clear();
	sorted_.reserve(systems_.size());

	while (!ready.empty())
	{
		std::size_t node = ready.front();
		ready.erase(ready.begin());

		sorted_.push_back(node);

		for (std::size_t next : adjacency[node])
		{
			if (--indegree[next] == 0)
			{
				ready.insert(std::ranges::upper_bound(ready, next), next);
			}
		}
	}

	OP_CHECK(sorted_.size() == systems_.size() &&
		"Systems forming a dependency cycle");

	OP_LOG_DEBUG("sorted {} systems in phase '{}':", sorted_.size(), label_);
	for (std::size_t i = 0; i < sorted_.size(); i++)
	{
		OP_LOG_DEBUG("{} {}", i, systems_[sorted_[i]].label);
	}

}

} // namespace engine
