#pragma once

#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/RenderPlugin.hpp"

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
void copy(entt::registry& render)
{
	entt::registry& main = render.ctx().get<MainRegistry>();

	for (auto [entity, link, component] :
		main.view<RenderEntity, ComponentType>().each())
	{
		render.emplace_or_replace<ComponentType>(link.entity, component);
	}
}

template<typename ComponentType>
void move(entt::registry& render)
{
	entt::registry& main = render.ctx().get<MainRegistry>();

	for (auto [entity, link, component] :
		main.view<RenderEntity, ComponentType>().each())
	{
		render.emplace_or_replace<ComponentType>(link.entity, std::move(component));
	}

	main.clear<ComponentType>();
}

} // namespace systems

struct ExtractPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
