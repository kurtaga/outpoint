#pragma once

#include <type_traits>
#include <vector>

#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/Relation.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

// Schedule tag.
struct Extract
{
};

struct SyncToRender
{
};

struct RenderEntity
{
	entt::entity entity = entt::null;

	operator entt::entity() const { return entity; }
};

struct MainEntity
{
	entt::entity entity = entt::null;

	operator entt::entity() const { return entity; }
};

struct MainRegistry
{
	entt::registry* registry = nullptr;

	// x.-> operator is recursively interpreted as (x.operator->())->
	// until a raw pointer comes out.
	// https://eel.is/c++draft/over.ref
	entt::registry* operator->() const { return registry; }

	operator entt::registry&() const { return *registry; }
};

namespace extract
{

template<typename ComponentType>
void copy(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	// TODO: understand better why not std::is_empty_v.
	// ENTT_NO_ETO page_size overrides it.
	// if constexpr (std::is_empty_v<ComponentType>)
	if constexpr (entt::component_traits<ComponentType>::page_size == 0)
	{
		for (auto [mainEntity, renderEntity] :
			mainRegistry.view<RenderEntity, ComponentType>().each())
		{
			renderRegistry.emplace_or_replace<ComponentType>(renderEntity);
		}
	}
	else
	{
		for (auto [mainEntity, renderEntity, component] :
			mainRegistry.view<RenderEntity, ComponentType>().each())
		{
			renderRegistry.emplace_or_replace<ComponentType>(
				renderEntity, component);
		}
	}
}

// TODO: probably do the concept of mirroring (clear + copy)?
template<typename ComponentType>
void clear(entt::registry& renderRegistry)
{
	renderRegistry.clear<ComponentType>();
}

template<typename ComponentType>
void move(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	if constexpr (entt::component_traits<ComponentType>::page_size == 0)
	{
		// Tag (empty) component, nothing to std::move.
		copy<ComponentType>(renderRegistry);
	}
	else
	{
		for (auto [mainEntity, renderEntity, component] :
			mainRegistry.view<RenderEntity, ComponentType>().each())
		{
			renderRegistry.emplace_or_replace<ComponentType>(
				renderEntity, std::move(component));
		}
	}

	mainRegistry.clear<ComponentType>();
}

template<typename RelationTag>
void relation(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainEntity, renderEntity, relation] :
		mainRegistry.view<RenderEntity, Relation<RelationTag>>().each())
	{
		const auto* targetRenderEntity =
			mainRegistry.try_get<RenderEntity>(relation);
		if (!targetRenderEntity)
		{
			continue; // target not synced yet
		}

		if (!renderRegistry.all_of<Relation<RelationTag>>(renderEntity))
		{
			renderRegistry.emplace<Relation<RelationTag>>(
				renderEntity, *targetRenderEntity);
		}
	}
}

} // namespace extract

namespace reverse_extract
{

template<typename ComponentType>
void move(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	if constexpr (entt::component_traits<ComponentType>::page_size == 0)
	{
		for (auto [renderEntity, mainEntity] :
			renderRegistry.view<ComponentType, MainEntity>().each())
		{
			// Tag (empty) component, nothing to std::move.
			mainRegistry.emplace_or_replace<ComponentType>(mainEntity);
		}
	}
	else
	{
		for (auto [renderEntity, component, mainEntity] :
			renderRegistry.view<ComponentType, MainEntity>().each())
		{
			mainRegistry.emplace_or_replace<ComponentType>(
				mainEntity, std::move(component));
		}
	}

	renderRegistry.clear<ComponentType>();
}

} // namespace reverse_extract

struct ExtractPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
