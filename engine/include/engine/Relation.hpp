#pragma once

#include <entt/entt.hpp>

namespace engine
{

// TODO: think about immutable objects and invariant enforcement through hooks only?
// That way you can truly embrace relations and their invariants.

// NOTE: these types are components meant to be attached to entities.
// They provide storage for expressing relationships, but do not by themselves
// enforce invariants such as cardinality (1:1, 1:n, n:m) or symmetry.
// Those rules are enforced by the code that creates, updates and
// removes them (systems).

// A typed 1:1 relation component.
// The entity with this component "has a T relation to" target.
// Tag: semantic label type (e.g. Parent, ChildOf).
template <typename Tag>
struct Relation
{
	entt::entity target = entt::null;
};

// A typed 1:N adjacency list component with
// fixed capacity (no dynamic allocation).
// The entity with this component "has a T relation to"
// each entity in targets[0..size).
// Tag: semantic label type (e.g. Children, VisibleFrom).
// N:  maximum number of targets stored.
template <typename Tag, std::size_t N>
struct Relations
{
	std::size_t size = 0;
	std::array<entt::entity, N> targets{};
};

// Represents a single relationship instance between two entities.
// Intended for modeling join tables using dedicated edge entities.
// Tag: semantic label type (e.g. ChildOf, VisibleFrom).
template <typename Tag>
struct Edge
{
	entt::entity from = entt::null;
	entt::entity to = entt::null;
};

} // namespace engine