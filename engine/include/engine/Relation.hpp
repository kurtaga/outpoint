#pragma once

#include <array>

#include <entt/entt.hpp>

namespace engine
{

// TODO: think about immutable objects and invariant enforcement through hooks only?
// That way you can truly embrace relations and their invariants.

// TODO: technically you could copy all/some relations automatically on sync.
// Probably we do not want that, just a thing to think about (why not?).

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
    static constexpr bool in_place_delete = true;

    static void on_construct(entt::registry& registry,
        const entt::entity entity)
    {
        if constexpr (requires { Tag::on_construct(registry, entity); })
        {
            Tag::on_construct(registry, entity);
        }
    }

    static void on_destroy(entt::registry& registry,
        const entt::entity entity)
    {
        if constexpr (requires { Tag::on_destroy(registry, entity); })
        {
            Tag::on_destroy(registry, entity);
        }
    }

    // Const to sort of achieve immutability (could technically const_cast or
    // mem_cpy over it). But this forces only emplace and remove,
    // which then fire hooks to achieve invariants.
    const entt::entity target = entt::null; 
};

// A typed 1:N adjacency list component with
// fixed capacity (no dynamic allocation).
// The entity with this component "has a T relation to"
// each entity in targets[0..size).
// Tag: semantic label type (e.g. Children, VisibleFrom).
// N:  maximum number of targets stored.
template <typename Tag, std::size_t N = Tag::max_size>
struct Relations
{
    static void on_construct(entt::registry& registry,
        const entt::entity entity)
    {
        if constexpr (requires { Tag::on_construct(registry, entity); })
        {
            Tag::on_construct(registry, entity);
        }
    }

    static void on_destroy(entt::registry& registry,
        const entt::entity entity)
    {
        if constexpr (requires { Tag::on_destroy(registry, entity); })
        {
            Tag::on_destroy(registry, entity);
        }
    }

    //std::vector<entt::entity> targets;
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