#include "engine/TransformPlugin.hpp"

#include <unordered_set>

#include "core/Assert.hpp"
#include "engine/Engine.hpp"
#include "engine/HierarchyPlugin.hpp"
#include "engine/MainPlugin.hpp"

namespace engine
{

using namespace entt::literals;

namespace // anonymous
{

constexpr entt::id_type LOCAL_TRANSFORM_CHANGED = "local_transform_changed"_hs;

void propagate_to_children(entt::registry& registry,
	const glm::dmat4& parentLocalToWorld, const entt::entity parent)
{
	const auto* children =
		registry.try_get<InverseRelation<ChildOf>>(parent);

	if (!children)
	{
		return;
	}

	for (auto child : children->sources)
	{
		auto* localTransform = registry.try_get<LocalTransform>(child);
		if (!localTransform)
		{
			continue;
		}

		const glm::dmat4 localToWorld =
			parentLocalToWorld * localTransform->localToParent;
		
		registry.emplace_or_replace<WorldTransform>(child,
			WorldTransform{ .localToWorld = localToWorld });

		propagate_to_children(registry, localToWorld, child);
	}
}

void propagate_world_transforms(entt::registry& registry)
{
	auto& localTransformChanged =
		registry.storage<entt::reactive>(LOCAL_TRANSFORM_CHANGED);
	auto& worldTransformChanged =
		registry.storage<entt::reactive>(WORLD_TRANSFORM_CHANGED);

	// Deduplicate by finding highest ancestor (subtree root) entity of
	// all changed entities, before propagating.
	std::unordered_set<entt::entity> topmostChangedEntities;
	for (auto entity : localTransformChanged)
	{
		bool hasChangedAncestor = false;

		auto current = entity;
		while (auto* parent = registry.try_get<Relation<ChildOf>>(current))
		{
			current = parent->target;

			if (localTransformChanged.contains(current))
			{
				// An ancestor changed too, so propagating from it
				// will cover this entity.
				hasChangedAncestor = true;
				break;
			}
		}

		if (!hasChangedAncestor)
		{
			topmostChangedEntities.insert(entity);
		}
	}

	localTransformChanged.clear();
	worldTransformChanged.clear();

	for (auto entity : topmostChangedEntities)
	{
		glm::dmat4 parentLocalToWorld{ 1.0 };
		if (const auto* parent = registry.try_get<Relation<ChildOf>>(entity))
		{
			if (const auto* parentWorldTransform =
				registry.try_get<WorldTransform>(parent->target))
			{
				parentLocalToWorld = parentWorldTransform->localToWorld;
			}
		}

		const auto& localTransform = registry.get<LocalTransform>(entity);

		const glm::dmat4 localToWorld =
			parentLocalToWorld * localTransform.localToParent;

		 // registry::emplace_or_replace calls registry::patch internally.
		registry.emplace_or_replace<WorldTransform>(entity,
			WorldTransform{ .localToWorld = localToWorld });

		propagate_to_children(registry, localToWorld, entity);
	}
}

} // anonymous namespace

void TransformPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(TransformPlugin, HierarchyPlugin);
}

void TransformPlugin::build(Engine& engine)
{
	auto& registry = engine.registry<Main>();

	registry.storage<entt::reactive>(LOCAL_TRANSFORM_CHANGED)
		.on_construct<LocalTransform>()
		.on_update<LocalTransform>();

	registry.storage<entt::reactive>(WORLD_TRANSFORM_CHANGED)
		.on_construct<WorldTransform>()
		.on_update<WorldTransform>();

	OP_ADD_SYSTEM(Main, PostUpdate, propagate_world_transforms);
}

} // namespace engine