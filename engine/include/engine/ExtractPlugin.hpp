#pragma once

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "engine/detail/EnttEntity.hpp"
#include "engine/Engine.hpp"

namespace engine  
{

template<typename WorldTag>
struct SyncAdded
{
	entt::reactive_mixin<entt::storage<void>> storage;
};

template<typename WorldTag>
struct SyncRemoved
{
	entt::reactive_mixin<entt::storage<EnttEntity>> storage;
};

template<typename WorldTag>
struct SyncTo
{
};

template<typename WorldTag>
struct SyncedTo
{
	entt::entity entity = entt::null;

	static void on_destroy(entt::registry& registry,
		entt::entity entity)
	{
		auto& syncedTo = registry.get<SyncedTo<WorldTag>>(entity);

		auto& removed = registry.ctx().get<SyncRemoved<WorldTag>>();

		if (!removed.storage.contains(entity))
		{
			removed.storage.emplace(entity, syncedTo.entity);
		}
	}

	constexpr operator entt::entity() const noexcept { return entity; }
};

// Specialize as we don't want to destroy entities in the main world,
// when the synced entity gets destroyed in the target world.
template<>
struct SyncedTo<Main>
{
	entt::entity entity = entt::null;

	constexpr operator entt::entity() const noexcept { return entity; }
};

namespace detail
{

template<typename WorldTag>
void sync_entities(entt::registry& target, entt::registry* main)
{
	auto& added = main->ctx().get<SyncAdded<WorldTag>>();
	auto& removed = main->ctx().get<SyncRemoved<WorldTag>>();

	for (auto mainEntity : added.storage)
	{
		if (!main->valid(mainEntity))
		{
			continue;
		}

		entt::entity syncedEntity = target.create();

		target.emplace<SyncedTo<Main>>(syncedEntity,
			SyncedTo<Main>{ .entity = mainEntity });

		main->emplace<SyncedTo<WorldTag>>(mainEntity,
			SyncedTo<WorldTag>{ .entity = syncedEntity });
	}

	added.storage.clear();

	for (auto [mainEntity, syncedEntity] : removed.storage.each())
	{
		if (target.valid(syncedEntity))
		{
			target.destroy(syncedEntity);
		}
	}

	removed.storage.clear();
}

} // namespace detail

template<typename WorldTag, typename StageTag>
struct ExtractPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasWorld<WorldTag>() &&
			"ExtractPlugin requires world");
	}

	void build(Engine& engine)
	{
		engine.addSchedule<WorldTag, StageTag>();

		engine.setExtract<WorldTag>(
			// FIXME: captures by reference to entt::dense_map values,
			// which might be moved if the map needs to rehash.
			[&extractSchedule = engine.schedule<WorldTag, StageTag>()]
				(entt::registry& main, entt::registry& target) mutable
			{
				// Inject the main registry into the
				// target registry's context.
				target.ctx().emplace<entt::registry*>(&main);

				schedule::run_sequential(extractSchedule, target);

				target.ctx().erase<entt::registry*>();
			});

		auto& mainRegistry = engine.registry<Main>();

		auto& added = mainRegistry.ctx().emplace<SyncAdded<WorldTag>>();
		added.storage.bind(mainRegistry);
		added.storage.template on_construct<SyncTo<WorldTag>>();

		auto& removed = mainRegistry.ctx().emplace<SyncRemoved<WorldTag>>();
		removed.storage.bind(mainRegistry);

		engine.addSystem<WorldTag, StageTag,
			&detail::sync_entities<WorldTag>>();
	}
};

} // namespace engine
