#pragma once

#include <entt/entt.hpp>

#include "engine/detail/EnttEntity.hpp"
#include "engine/Relation.hpp"

namespace engine
{

class Engine;

struct OrphanedChildren
{
	entt::reactive_mixin<entt::storage<EnttEntity>> storage;
};

struct ChildOf
{
};

template<>
struct RelationTraits<ChildOf>
{
	static constexpr bool multi_source = true;

	static void on_inverse_unrelate(entt::registry& registry,
		entt::entity parent);
};

struct HierarchyPlugin
{
	void build(Engine& engine);
};

} // namespace engine
