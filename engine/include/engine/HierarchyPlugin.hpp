#pragma once

#include <entt/entt.hpp>

#include "engine/Relation.hpp"
#include "engine/detail/EnttEntity.hpp"

namespace engine
{

class Engine;

struct OrphanedChildren
{
	entt::reactive_mixin<entt::storage<EnttEntity>> storage;
};

// Relation tag.
// Called "ChildOf" instead of "Parent" to avoid ambiguity.
// As "Parent" component could be placed on both
// the parent and the child entity.
struct ChildOf
{
};

template<>
struct RelationTraits<ChildOf>
{
	// One parent can have many children (sources).
	static constexpr bool multi_source = true;

	static void on_inverse_unrelate(
		entt::registry& registry, entt::entity parent);
};

struct HierarchyPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
