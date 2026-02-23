#pragma once

#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/Relation.hpp"
#include "engine/detail/EnttEntity.hpp"

namespace engine
{

using namespace entt::literals;

struct ChildOf
{
};

template<>
struct RelationTraits<ChildOf> : RelationTraitsBase<ChildOf>
{
	static constexpr bool multi_source = true;

	static void on_target_detach(entt::registry& registry,
		entt::entity parent)
	{
		auto& relationTarget = registry.get<RelationTarget<ChildOf>>(parent);
		auto& pending = registry.ctx()
			.get<entt::reactive_mixin<entt::storage<detail::EnttEntity>>>(
				"hierarchy_orphaned"_hs);

		for (auto child : relationTarget.sources)
		{
			if (!pending.contains(child))
			{
				pending.emplace(child, parent);
			}
		}
	}
};

namespace // anonymous
{

void flush_pending_destroys(World& world)
{
	auto& pending = world.registry().ctx()
		.get<entt::reactive_mixin<entt::storage<detail::EnttEntity>>>(
			"hierarchy_orphaned"_hs);

	// Destroying children may enqueue grandchildren, so loop
	// until fully drained.
	while (pending.size() > 0)
	{
		std::vector<entt::entity> toDestroy;

		for (auto [child, parent] : pending.each())
		{
			if (!world.registry().valid(parent))
			{
				if (world.registry().valid(child))
				{
					toDestroy.push_back(child);
				}
			}
		}

		pending.clear();

		for (auto entity : toDestroy)
		{
			if (world.registry().valid(entity))
			{
				world.registry().destroy(entity);
			}
		}
	}
}

} // anonymous namespace

struct HierarchyPlugin
{
	void build(Engine& engine)
	{
		auto& registry = engine.main().registry();

		auto& pending = registry.ctx()
			.emplace_as<entt::reactive_mixin<entt::storage<detail::EnttEntity>>>(
				"hierarchy_orphaned"_hs);
		pending.bind(registry);

		engine.scheduler().addSystem<Stage::PostUpdate>([&engine]()
			{
				flush_pending_destroys(engine.main());
			});
	}
};

} // namespace engine
