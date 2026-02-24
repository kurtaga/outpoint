#pragma once

#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/Relation.hpp"
#include "engine/detail/EnttEntity.hpp"

namespace engine
{

struct OrphanedChildren
{
	entt::reactive_mixin<entt::storage<detail::EnttEntity>> storage;
};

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
		auto& orphaned = registry.ctx().get<OrphanedChildren>();

		for (auto child : relationTarget.sources)
		{
			if (!orphaned.storage.contains(child))
			{
				orphaned.storage.emplace(child, parent);
			}
		}
	}
};

namespace // anonymous
{

void flush_pending_destroys(entt::registry& registry,
	OrphanedChildren& orphaned)
{
	// Destroying children may enqueue grandchildren, so loop
	// until fully drained.
	while (orphaned.storage.size() > 0)
	{
		std::vector<entt::entity> toDestroy;

		for (auto [child, parent] : orphaned.storage.each())
		{
			if (!registry.valid(parent))
			{
				if (registry.valid(child))
				{
					toDestroy.push_back(child);
				}
			}
		}

		orphaned.storage.clear();

		for (auto entity : toDestroy)
		{
			if (registry.valid(entity))
			{
				registry.destroy(entity);
			}
		}
	}
}

} // anonymous namespace

struct HierarchyPlugin
{
	void build(Engine& engine)
	{
		auto& main = engine.world<Main>();

		auto& orphaned = main.registry().ctx().emplace<OrphanedChildren>();
		orphaned.storage.bind(main.registry());

		main.schedule<PostUpdate>().addSystem<&flush_pending_destroys>();
	}
};

} // namespace engine
