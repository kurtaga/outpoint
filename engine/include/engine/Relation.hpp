#pragma once

#include <algorithm>
#include <vector>

#include <entt/entt.hpp>

namespace engine
{

template<class RelationTag>
struct RelationTraits
{
	static constexpr bool multi_source = false;
};

template<class RelationTag>
inline constexpr bool multi_source_v = []() consteval
{
	if constexpr (requires { RelationTraits<RelationTag>::multi_source; })
	{
		return RelationTraits<RelationTag>::multi_source;
	}
	else
	{
		return false;
	}
}();

// Forward declarations.
template<typename RelationTag>
struct Relation;

template<typename RelationTag, bool = multi_source_v<RelationTag>>
struct InverseRelation;

namespace detail
{

// Inverse relation maintenance.
// Called when a Relation<Tag> is added on source entity.
// Adds the InverseRelation<Tag> to target entity.
template<typename RelationTag>
void add_inverse(
	entt::registry& registry, entt::entity source, entt::entity target)
{
	if constexpr (multi_source_v<RelationTag>)
	{
		// Append.
		auto& inverse =
			registry.get_or_emplace<InverseRelation<RelationTag>>(target);
		inverse.sources.push_back(source);
	}
	else
	{
		// Overwrite.
		registry.emplace_or_replace<InverseRelation<RelationTag>>(
			target, InverseRelation<RelationTag>{.source = source});
	}
}

// Called when a Relation<Tag> component is removed on source entity.
// Removes the InverseRelation<Tag> from target entity.
template<typename RelationTag>
void remove_inverse(
	entt::registry& registry, entt::entity source, entt::entity target)
{
	auto* inverse = registry.try_get<InverseRelation<RelationTag>>(target);

	if (!inverse)
	{
		return; // re-entrant resolve
	}

	if constexpr (multi_source_v<RelationTag>)
	{
		auto& sources = inverse->sources;
		auto it = std::find(sources.begin(), sources.end(), source);

		if (it == sources.end())
		{
			return; // re-entrant resolve
		}

		// Swap-and-pop.
		*it = sources.back();
		sources.pop_back();

		if (sources.empty())
		{
			registry.remove<InverseRelation<RelationTag>>(target);
		}
	}
	else
	{
		if (inverse->source == entt::null)
		{
			// Re-entrant resolve.
			return;
		}

		inverse->source = entt::null;

		registry.remove<InverseRelation<RelationTag>>(target);
	}
}

// Called when the InverseRelation<Tag> is removed on target entity.
// Removes the Relation<Tag> component from source entity.
// This results in re-entry.
template<typename RelationTag>
void remove_relations(entt::registry& registry, entt::entity target)
{
	auto& inverse = registry.get<InverseRelation<RelationTag>>(target);

	if constexpr (multi_source_v<RelationTag>)
	{
		auto sources = std::move(inverse.sources);

		for (auto source : sources)
		{
			if (registry.valid(source))
			{
				registry.remove<Relation<RelationTag>>(source);
			}
		}
	}
	else
	{
		auto source = inverse.source;

		inverse.source = entt::null;

		if (registry.valid(source))
		{
			registry.remove<Relation<RelationTag>>(source);
		}
	}
}

} // namespace detail

template<typename RelationTag>
struct Relation
{
	static constexpr bool in_place_delete = true;

	const entt::entity target = entt::null;

	constexpr operator entt::entity() const noexcept { return target; }

	static void on_construct(entt::registry& registry, entt::entity entity)
	{
		auto& relation = registry.get<Relation<RelationTag>>(entity);

		detail::add_inverse<RelationTag>(registry, entity, relation.target);

		if constexpr (requires {
						  RelationTraits<RelationTag>::on_relate(
							  registry, entity);
					  })
		{
			RelationTraits<RelationTag>::on_relate(registry, entity);
		}
	}

	static void on_destroy(entt::registry& registry, entt::entity entity)
	{
		if constexpr (requires {
						  RelationTraits<RelationTag>::on_unrelate(
							  registry, entity);
					  })
		{
			RelationTraits<RelationTag>::on_unrelate(registry, entity);
		}

		auto& relation = registry.get<Relation<RelationTag>>(entity);

		detail::remove_inverse<RelationTag>(registry, entity, relation.target);
	}
};

template<typename RelationTag>
struct InverseRelation<RelationTag, false>
{
	entt::entity source = entt::null;

	constexpr operator entt::entity() const noexcept { return source; }

	static void on_destroy(entt::registry& registry, entt::entity entity)
	{
		if constexpr (requires {
						  RelationTraits<RelationTag>::on_inverse_unrelate(
							  registry, entity);
					  })
		{
			RelationTraits<RelationTag>::on_inverse_unrelate(registry, entity);
		}

		detail::remove_relations<RelationTag>(registry, entity);
	}
};

template<typename RelationTag>
struct InverseRelation<RelationTag, true>
{
	std::vector<entt::entity> sources;

	static void on_destroy(entt::registry& registry, entt::entity entity)
	{
		if constexpr (requires {
						  RelationTraits<RelationTag>::on_inverse_unrelate(
							  registry, entity);
					  })
		{
			RelationTraits<RelationTag>::on_inverse_unrelate(registry, entity);
		}

		detail::remove_relations<RelationTag>(registry, entity);
	}
};

} // namespace engine
