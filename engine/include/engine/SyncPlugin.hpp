#pragma once

#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/detail/EnttEntity.hpp"

namespace engine
{

using namespace entt::literals;

struct Sync
{
};

struct RenderEntity
{
	entt::entity entity = entt::null;

	static void on_destroy(entt::registry& registry,
		entt::entity entity)
	{
		auto& self = registry.get<RenderEntity>(entity);

		auto& removed = registry.ctx()
			.get<entt::reactive_mixin<entt::storage<detail::EnttEntity>>>(
				"sync_removed"_hs);
		if (!removed.contains(entity))
		{
			removed.emplace(entity, self.entity);
		}
	}
};

struct MainEntity
{
	entt::entity entity = entt::null;
};

namespace // anonymous
{

void sync_entities(World& main, World& render)
{
	auto& added = main.registry().ctx()
		.get<entt::reactive_mixin<entt::storage<void>>>("sync_added"_hs);
	auto& removed = main.registry().ctx()
		.get<entt::reactive_mixin<entt::storage<detail::EnttEntity>>>(
			"sync_removed"_hs);

	for (auto mainEntity : added)
	{
		if (!main.registry().valid(mainEntity))
		{
			continue;
		}

		entt::entity renderEntity = render.registry().create();

		render.registry().emplace<MainEntity>(renderEntity,
			MainEntity{ .entity = mainEntity });

		main.registry().emplace<RenderEntity>(mainEntity,
			RenderEntity{ .entity = renderEntity });
	}

	for (auto [mainEntity, renderEntity] : removed.each())
	{
		if (render.registry().valid(renderEntity))
		{
			render.registry().destroy(renderEntity);
		}
	}

	added.clear();
	removed.clear();
}

} // anonymous namespace

struct SyncPlugin
{
	void build(Engine& engine)
	{
		auto& registry = engine.main().registry();

		auto& added = registry.ctx()
			.emplace_as<entt::reactive_mixin<entt::storage<void>>>(
				"sync_added"_hs);
		added.bind(registry);
		added.on_construct<Sync>();

		auto& removed = registry.ctx()
			.emplace_as<entt::reactive_mixin<entt::storage<detail::EnttEntity>>>(
				"sync_removed"_hs);
		removed.bind(registry);

		engine.scheduler().addSystem<Stage::Sync>([&engine]()
			{
				sync_entities(engine.main(), engine.render());
			});
	}
};

} // namespace engine
