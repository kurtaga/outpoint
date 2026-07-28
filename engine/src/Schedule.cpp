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
	// Gather every system of each set.
	std::unordered_map<entt::id_type, std::vector<std::size_t>> membersOf;
	for (std::size_t i = 0; i < systems_.size(); i++)
	{
		for (entt::id_type set : systems_[i].inSets)
		{
			membersOf[set].push_back(i);
		}
	}

	// NOTE: adjacency list, not adjacency matrix.
	std::vector<std::vector<std::size_t>> adjacency(systems_.size());
	std::vector<int> indegree(systems_.size(), 0);

	auto edge = [&](const std::size_t from, const std::size_t to)
	{
		adjacency[from].push_back(to);
		indegree[to]++;
	};

	// TODO: better understand this edge adjacency building with sets.
	auto expand = [&](std::size_t i, entt::id_type set, bool isAfter)
	{
		auto it = membersOf.find(set);
		if (it == membersOf.end())
		{
			OP_LOG_WARN("system '{}' orders {} a set with no members in "
				"schedule '{}'", systems_[i].label,
				isAfter ? "after" : "before", label_);

			return;
		}

		for (std::size_t member : it->second)
		{
			if (member == i)
			{
				continue; // a system ordering against its own set
			}

			isAfter ? edge(member, i) : edge(i, member);
		}
	};

	for (std::size_t i = 0; i < systems_.size(); i++)
	{
		for (entt::id_type set : systems_[i].afterSets)
		{
			expand(i, set, /*isAfter=*/true);
		}

		for (entt::id_type set : systems_[i].beforeSets)
		{
			expand(i, set, /*isAfter=*/false);
		}
	}

	// Kahn's algorithm from here below.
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

	if (sorted_.size() != systems_.size())
	{
		OP_LOG_ERROR("dependency cycle in schedule '{}'; unscheduled systems:",
			label_);
		for (std::size_t i = 0; i < systems_.size(); i++)
		{
			if (indegree[i] > 0)
			{
				OP_LOG_ERROR("  {}", systems_[i].label);
			}
		}
	}

	OP_CHECK(sorted_.size() == systems_.size() &&
		"Systems forming a dependency cycle");

	OP_LOG_DEBUG("sorted {} systems in schedule '{}':", sorted_.size(), label_);
	for (std::size_t i = 0; i < sorted_.size(); i++)
	{
		OP_LOG_DEBUG("{} {}", i, systems_[sorted_[i]].label);
	}

}

} // namespace engine