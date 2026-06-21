#include "engine/HierarchyPlugin.hpp"

#include <entt/entt.hpp>

#include "core/Assert.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"

namespace engine
{

void RelationTraits<ChildOf>::on_inverse_unrelate(entt::registry& registry,
	entt::entity parent)
{
	auto& orphaned = registry.ctx().get<OrphanedChildren>();

	auto& children = registry.get<InverseRelation<ChildOf>>(parent).sources;
	for (auto child : children)
	{
		if (!orphaned.storage.contains(child))
		{
			orphaned.storage.emplace(child, parent);
		}
	}
}

namespace // anonymous
{

void flush_pending_destroys(entt::registry& registry)
{
	auto& orphaned = registry.ctx().get<OrphanedChildren>();

	// Destroying children may enqueue grand children, so loop
	// until fully drained.
	while (orphaned.storage.size() > 0)
	{
		std::vector<entt::entity> toDestroy;

		for (auto [child, parent] : orphaned.storage.each())
		{
			if (!registry.valid(parent))
			{
				if (registry.valid(child))
				{
					toDestroy.push_back(child);
				}
			}
		}

		orphaned.storage.clear();

		for (auto entity : toDestroy)
		{
			if (registry.valid(entity))
			{
				registry.destroy(entity);
			}
		}
	}
}

} // anonymous namespace

void HierarchyPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(HierarchyPlugin, MainPlugin);
}

void HierarchyPlugin::build(Engine& engine)
{
	auto& orphaned = engine.registry<Main>()
		.ctx().emplace<OrphanedChildren>();
	orphaned.storage.bind(engine.registry<Main>());

	engine.addSystem<Main, PostUpdate>(flush_pending_destroys);
}


} // namespace engine
