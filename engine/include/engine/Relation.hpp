#pragma once

#include <algorithm>
#include <vector>

#include <entt/entt.hpp>

namespace engine
{

template<class Tag>
struct RelationTraits
{
	// (multi_target, multi_source) : cardinality
	// (false, false) : 1:1
	// (true, false) : 1:n
	// (false, true) : n:1
	// (true, true) : n:m

	static constexpr bool multi_target = false;
	static constexpr bool multi_source = false;
};

namespace detail
{

// TODO: understand better why the ternary below does not work.
// Has something to do with ternary operator evaluating both branches.
// https://blog.knatten.org/2023/01/02/why-we-probably-shouldnt-have-constexpr-conditional-operator/ 
//template < class Tag>
//constexpr bool multi_target_v =
//	requires { RelationTraits<Tag>::multi_target; }
//		? RelationTraits<Tag>::multi_target
//		: false;
// For this reason we use consteval functions below.

// consteval means must always be evaluted at compile time.
template<class Tag>
consteval bool get_multi_target()
{
	if constexpr (requires { RelationTraits<Tag>::multi_target; })
	{
		return RelationTraits<Tag>::multi_target;
	}
	else
	{
		return false;
	}
}

template<class Tag>
consteval bool get_multi_source()
{
	if constexpr (requires { RelationTraits<Tag>::multi_source; })
	{
		return RelationTraits<Tag>::multi_source;
	}
	else
	{
		return false;
	}
}

} // namespace detail

template<class Tag>
constexpr bool multi_target_v = detail::get_multi_target<Tag>();

template<class Tag>
constexpr bool multi_source_v = detail::get_multi_source<Tag>();

// Forward declarations.
template<typename Tag, bool = multi_target_v<Tag>>
struct Relation;

template<typename Tag, bool = multi_source_v<Tag>>
struct RelationTarget;

namespace detail
{

template<typename Tag>
void add_to_target(entt::registry& registry, entt::entity source,
	entt::entity target)
{
	if constexpr (multi_source_v<Tag>)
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

	if constexpr (multi_source_v<Tag>)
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

	if constexpr (multi_source_v<Tag>)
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
