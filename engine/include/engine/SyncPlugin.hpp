#pragma once

#include <vector>

#include <entt/entt.hpp>

#include "engine/Relation.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct AddedSync
{
	std::vector<entt::entity> mainEntities;
};

struct RemovedSync
{
	std::vector<entt::entity> renderEntities;
};

struct RenderWorld
{
};

using RenderEntity = Relation<RenderWorld>;

struct MainWorld
{
};

using MainEntity = Relation<MainWorld>;

struct SyncEntity
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		auto& added = registry.ctx().get<AddedSync>();

		added.mainEntities.push_back(entity);
	}

	static void on_destroy(entt::registry& registry,
		const entt::entity entity)
	{
		auto& removed = registry.ctx().get<RemovedSync>();

		auto* renderEntity = registry.try_get<RenderEntity>(entity);
		if (renderEntity)
		{
			removed.renderEntities.push_back(renderEntity->target);
		}
	}
};

namespace // anonymous
{

void sync_entities(World& main, World& render)
{
	auto& added = main.registry().ctx().get<AddedSync>();
	auto& removed = main.registry().ctx().get<RemovedSync>();

	for (auto mainEntity : added.mainEntities)
	{
		if (!main.registry().valid(mainEntity))
		{
			continue;
		}

		entt::entity renderEntity = render.registry().create();

		render.registry().emplace<MainEntity>(renderEntity,
			MainEntity{ .target = mainEntity });
		main.registry().emplace<RenderEntity>(mainEntity,
			RenderEntity{ .target = renderEntity });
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
		engine.main().registry().ctx().emplace<AddedSync>();
		engine.main().registry().ctx().emplace<RemovedSync>();

		engine.scheduler().addSystem<Stage::Sync>([&engine]()
			{
				sync_entities(engine.main(), engine.render());
			});
	}
};

}