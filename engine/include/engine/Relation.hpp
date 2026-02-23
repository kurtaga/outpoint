#pragma once

#include <algorithm>
#include <vector>

#include <entt/entt.hpp>

namespace engine
{

template<class Tag>
struct RelationTraitsBase
{
	// (multi_target, multi_source) : cardinality
	// (false, false) : 1:1
	// (true, false) : 1:n
	// (false, true) : n:1
	// (true, true) : n:m

	static constexpr bool multi_target = false;

	static constexpr bool multi_source = false;
};

template<class Tag>
struct RelationTraits : RelationTraitsBase<Tag>
{
};

// Forward declarations.
template<typename Tag, bool = RelationTraits<Tag>::multi_target>
struct Relation;

template<typename Tag, bool = RelationTraits<Tag>::multi_source>
struct RelationTarget;

namespace detail
{

template<typename Tag>
void add_to_target(entt::registry& registry, entt::entity source,
	entt::entity target)
{
	if constexpr (RelationTraits<Tag>::multi_source)
	{
		auto& relationTarget = registry.get_or_emplace<RelationTarget<Tag>>(
			target);
		relationTarget.sources.push_back(source);
	}
	else
	{
		auto* relationTarget = registry.try_get<RelationTarget<Tag>>(target);
		if (relationTarget)
		{
			relationTarget->source = source;
		}
		else
		{
			registry.emplace<RelationTarget<Tag>>(target,
				RelationTarget<Tag>{ .source = source });
		}
	}
}

template<typename Tag>
void remove_from_target(entt::registry& registry, entt::entity source,
	entt::entity target)
{
	auto* relationTarget = registry.try_get<RelationTarget<Tag>>(target);
	if (!relationTarget)
	{
		return;
	}

	if constexpr (RelationTraits<Tag>::multi_source)
	{
		auto& sources = relationTarget->sources;
		auto it = std::find(sources.begin(), sources.end(), source);
		if (it != sources.end())
		{
			*it = sources.back();
			sources.pop_back();
		}
	}
	else
	{
		relationTarget->source = entt::null;
	}
}

template<typename Tag>
void remove_sources(entt::registry& registry, entt::entity target)
{
	auto& t = registry.get<RelationTarget<Tag>>(target);

	if constexpr (RelationTraits<Tag>::multi_source)
	{
		auto sources = std::move(t.sources);
		for (auto source : sources)
		{
			if (registry.valid(source))
			{
				registry.remove<Relation<Tag>>(source);
			}
		}
	}
	else
	{
		auto source = t.source;
		t.source = entt::null;
		if (source != entt::null && registry.valid(source))
		{
			registry.remove<Relation<Tag>>(source);
		}
	}
}

} // namespace detail

template<typename Tag>
struct Relation<Tag, false>
{
	static constexpr bool in_place_delete = true;

	const entt::entity target = entt::null;

	static void on_construct(entt::registry& registry,
		entt::entity entity)
	{
		auto& rel = registry.get<Relation<Tag>>(entity);
		detail::add_to_target<Tag>(registry, entity, rel.target);

		if constexpr (requires {
			RelationTraits<Tag>::on_attach(registry, entity); })
		{
			RelationTraits<Tag>::on_attach(registry, entity);
		}
	}

	static void on_destroy(entt::registry& registry,
		entt::entity entity)
	{
		if constexpr (requires {
			RelationTraits<Tag>::on_detach(registry, entity); })
		{
			RelationTraits<Tag>::on_detach(registry, entity);
		}

		auto& rel = registry.get<Relation<Tag>>(entity);
		detail::remove_from_target<Tag>(registry, entity, rel.target);
	}
};

template<typename Tag>
struct Relation<Tag, true>
{
	std::vector<entt::entity> targets;

	static void on_construct(entt::registry& registry,
		entt::entity entity)
	{
		auto& rel = registry.get<Relation<Tag>>(entity);
		for (auto target : rel.targets)
		{
			detail::add_to_target<Tag>(registry, entity, target);
		}

		if constexpr (requires {
			RelationTraits<Tag>::on_attach(registry, entity); })
		{
			RelationTraits<Tag>::on_attach(registry, entity);
		}
	}

	static void on_destroy(entt::registry& registry,
		entt::entity entity)
	{
		if constexpr (requires {
			RelationTraits<Tag>::on_detach(registry, entity); })
		{
			RelationTraits<Tag>::on_detach(registry, entity);
		}

		auto& rel = registry.get<Relation<Tag>>(entity);
		for (auto target : rel.targets)
		{
			detail::remove_from_target<Tag>(registry, entity, target);
		}
	}
};

template<typename Tag>
struct RelationTarget<Tag, false>
{
	entt::entity source = entt::null;

	static void on_destroy(entt::registry& registry, entt::entity entity)
	{
		if constexpr (requires {
			RelationTraits<Tag>::on_target_detach(registry, entity); })
		{
			RelationTraits<Tag>::on_target_detach(registry, entity);
		}

		detail::remove_sources<Tag>(registry, entity);
	}
};

template<typename Tag>
struct RelationTarget<Tag, true>
{
	std::vector<entt::entity> sources;

	static void on_destroy(entt::registry& registry, entt::entity entity)
	{
		if constexpr (requires {
			RelationTraits<Tag>::on_target_detach(registry, entity); })
		{
			RelationTraits<Tag>::on_target_detach(registry, entity);
		}

		detail::remove_sources<Tag>(registry, entity);
	}
};

} // namespace engine
