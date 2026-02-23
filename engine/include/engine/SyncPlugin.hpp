#pragma once

#include <vector>

#include <entt/entt.hpp>

#include "engine/Relation.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct SyncAdded
{
	std::vector<entt::entity> mainEntities;
};

struct SyncRemoved
{
	std::vector<entt::entity> renderEntities;
};

struct SyncedMain
{
};

struct SyncedRender
{
};

struct Sync
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		auto& added = registry.ctx().get<SyncAdded>();

		added.mainEntities.push_back(entity);
	}

	static void on_destroy(entt::registry& registry,
		const entt::entity entity)
	{
		auto& removed = registry.ctx().get<SyncRemoved>();

		auto* syncedRender = registry.try_get<Relation<SyncedRender>>(entity);
		if (syncedRender)
		{
			removed.renderEntities.push_back(syncedRender->target);
		}
	}
};

namespace // anonymous
{

void sync_entities(World& main, World& render)
{
	auto& added = main.registry().ctx().get<SyncAdded>();
	auto& removed = main.registry().ctx().get<SyncRemoved>();

	for (auto mainEntity : added.mainEntities)
	{
		if (!main.registry().valid(mainEntity))
		{
			continue;
		}

		entt::entity renderEntity = render.registry().create();

		render.registry().emplace<Relation<SyncedMain>>(renderEntity,
			Relation<SyncedMain>{ .target = mainEntity });
		main.registry().emplace<Relation<SyncedRender>>(mainEntity,
			Relation<SyncedRender>{ .target = renderEntity });
	}

	for (auto renderEntity : removed.renderEntities)
	{
		if (render.registry().valid(renderEntity))
		{
			render.registry().destroy(renderEntity);
		}
	}

	added.mainEntities.clear();
	removed.renderEntities.clear();
}

} // anonymous namespace

struct SyncPlugin
{
	void build(Engine& engine)
	{
		auto& registry = engine.main().registry();

		registry.ctx().emplace<SyncAdded>();
		registry.ctx().emplace<SyncRemoved>();

		engine.scheduler().addSystem<Stage::Sync>([&engine]()
			{
				sync_entities(engine.main(), engine.render());
			});
	}
};

}