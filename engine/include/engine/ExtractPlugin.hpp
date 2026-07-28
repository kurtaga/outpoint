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

template<typename Component>
void copy(entt::registry& render)
{
	entt::registry& main = render.ctx().get<MainRegistry>();

	for (auto [entity, link, component] :
		main.view<RenderEntity, Component>().each())
	{
		render.emplace_or_replace<Component>(link.entity, component);
	}
}

template<typename Component>
void move(entt::registry& render)
{
	entt::registry& main = render.ctx().get<MainRegistry>();

	for (auto [entity, link, component] :
		main.view<RenderEntity, Component>().each())
	{
		render.emplace_or_replace<Component>(link.entity, std::move(component));
	}

	main.clear<Component>();
}

} // namespace systems

struct ExtractPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
