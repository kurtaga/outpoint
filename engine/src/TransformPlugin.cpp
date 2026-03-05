#include "engine/TransformPlugin.hpp"

#include <unordered_set>

#include "core/Assert.hpp"
#include "engine/Engine.hpp"
#include "engine/HierarchyPlugin.hpp"

namespace engine
{

struct TransformChanged
{
	entt::reactive_mixin<entt::storage<void>> storage;
};

namespace // anonymous
{

void propagate_to_children(entt::registry& registry,
	const glm::dmat4& parentGlobal, entt::entity parent)
{
	auto* children =
		registry.try_get<InverseRelation<ChildOf>>(parent);

	if (!children)
	{
		return;
	}

	for (auto child : children->sources)
	{
		auto* transform = registry.try_get<Transform>(child);
		if (!transform)
		{
			continue;
		}

		auto& global = registry.get_or_emplace<GlobalTransform>(child);

		global.matrix = parentGlobal * transform->matrix;

		propagate_to_children(registry, global.matrix, child);
	}
}

void update_global_transforms(entt::registry& registry)
{
	auto& changed = registry.ctx().get<TransformChanged>();

	// Deduplicate by root before propagating.
	std::unordered_set<entt::entity> roots; 
	for (auto entity : changed.storage)
	{
		if (!registry.valid(entity))
		{
			continue;
		}

		auto current = entity;
		while (auto* parent = registry.try_get<Relation<ChildOf>>(current))
		{
			current = parent->target;
		}

		roots.insert(current);
	}

	changed.storage.clear();

	for (auto root : roots)
	{
		auto& transform = registry.get<Transform>(root);
		auto& global = registry.get<GlobalTransform>(root);
		global.matrix = transform.matrix;

		propagate_to_children(registry, global.matrix, root);
	}
}

} // anonymous namespace

void Transform::on_construct(entt::registry& registry,
	const entt::entity entity)
{
	registry.emplace<GlobalTransform>(entity);
}

void TransformPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<HierarchyPlugin>() &&
		"TransformPlugin requires HierarchyPlugin");
}

void TransformPlugin::build(Engine& engine)
{
	auto& registry = engine.registry<Main>();

	auto& changed = registry.ctx().emplace<TransformChanged>();
	changed.storage.bind(registry);
	changed.storage.on_construct<Transform>();
	changed.storage.on_update<Transform>();

	engine.addSystem<Main, PostUpdate, &update_global_transforms>();
}

} // namespace engine
