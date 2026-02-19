#pragma once

#include <entt/entt.hpp>

#include "engine/Engine.hpp"

namespace engine
{

struct PendingSync
{
	std::vector<entt::entity> added; // main world entities
	std::vector<entt::entity> removed; // render world entities
};

struct RenderEntity
{
	entt::entity entity;
};

struct MainEntity
{
	entt::entity entity;
};

struct Sync
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		auto& pending = registry.ctx().get<PendingSync>();

		pending.added.push_back(entity);
	}

	static void on_destroy(entt::registry& registry,
		const entt::entity entity)
	{
		auto& pending = registry.ctx().get<PendingSync>();

		auto* renderEntity = registry.try_get<RenderEntity>(entity);
		if (renderEntity)
		{
			pending.removed.push_back(renderEntity->entity);
		}
	}
};


namespace // anonymous
{

void sync_entities(World& main, World& render)
{
	auto& pending = main.registry().ctx().get<PendingSync>();

	for (auto entity : pending.added)
	{
		if (!main.registry().valid(entity))
		{
			continue;
		}

		entt::entity renderEntity = render.registry().create();

		render.registry().emplace<MainEntity>(renderEntity,
			MainEntity{ .entity = entity });
		main.registry().emplace<RenderEntity>(entity,
			RenderEntity{ .entity = renderEntity });
	}

	for (auto renderEntity : pending.removed)
	{
		if (render.registry().valid(renderEntity))
		{
			render.registry().destroy(renderEntity);
		}
	}

	pending.added.clear();
	pending.removed.clear();
}

} // anonymous namesapce

struct SyncPlugin
{
	void build(Engine& engine)
	{
		engine.main().registry().ctx().emplace<PendingSync>();

		engine.scheduler().addSystem<Stage::Sync>([&engine]()
			{
				sync_entities(engine.main(), engine.render());
			});
	}
};

}