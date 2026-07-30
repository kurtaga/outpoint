#pragma once

#include <type_traits>
#include <vector>

#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/Relation.hpp"

namespace engine
{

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

	operator entt::registry&() const { return *registry; }
};

namespace extract
{

template<typename ComponentType>
void copy(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();
	
	if constexpr (std::is_empty_v<ComponentType>)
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
			renderRegistry.emplace_or_replace<ComponentType>(renderEntity,
				component);
		}
	}
}

template<typename ComponentType>
void move(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (auto [mainEntity, renderEntity, component] :
		mainRegistry.view<RenderEntity, ComponentType>().each())
	{
		renderRegistry.emplace_or_replace<ComponentType>(renderEntity,
			std::move(component));
	}

	mainRegistry.clear<ComponentType>();
}

// TODO: review if even useful.
template<typename ComponentType>
void drop(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	std::vector<entt::entity> staleEntities;
	for (const entt::entity renderEntity :
		renderRegistry.view<MainEntity, ComponentType>())
	{
		if (!mainRegistry.all_of<ComponentType>(
			renderRegistry.get<MainEntity>(renderEntity)))
		{
			staleEntities.push_back(renderEntity);
		}
	}

	for (const entt::entity renderEntity : staleEntities)
	{
		renderRegistry.remove<ComponentType>(renderEntity);
	}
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
			renderRegistry.emplace<Relation<RelationTag>>(renderEntity,
				*targetRenderEntity);
		}
	}
}

} // namespace systems

struct ExtractPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine