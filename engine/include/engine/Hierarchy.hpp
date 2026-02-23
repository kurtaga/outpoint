#pragma once

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "engine/Relation.hpp"

namespace engine
{

struct PendingDestroy
{
};

// Relation(s) tag.
struct ParentOf
{
	static constexpr std::size_t max_size = 64;

	static void on_destroy(entt::registry& registry,
		const entt::entity entity)
	{
		auto& childList = registry.get<Relations<ParentOf>>(entity);

		for (std::size_t i = 0; i < childList.size; i++)
		{
			registry.remove<Relation<ChildOf>>(childList.targets[i]);
		}
	}
};

// Relation tag.
struct ChildOf
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		auto& childOf = registry.get<Relation<ChildOf>>(entity);

		auto& childList = registry.get_or_emplace<Relations<ParentOf>>(childOf.target);
		
		OP_CHECK(childList.size < ParentOf::max_size &&
			"Child list capacity exceeded");

		childList.targets[childList.size++] = entity;
	}

	static void on_destroy(entt::registry& registry,
		const entt::entity entity)
	{
		auto& childOf = registry.get<Relation<ChildOf>>(entity);

		// Parent might have been destroyed, and with it its child list.
		auto* childList = registry.try_get<Relations<ParentOf>>(childOf.target);

		if (!childList)
		{
			return; // parent and its child list already destroyed (do nothing)
		}

		for (std::size_t i = 0; i < childList->size; i++)
		{
			if (childList->targets[i] == entity)
			{
				// Swap and remove.
				childList->targets[i] =
					childList->targets[--childList->size]; // decrement size
				childList->targets[childList->size] = entt::null;
				
				break;
			}
		}

		if (childList->size == 0)
		{
			registry.remove<Relations<ParentOf>>(childOf.target);
		}
	}
};

struct HierarchyPlugin
{
	void build(Engine& engine)
	{
	}
};

} // namespace engine