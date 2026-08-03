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

constexpr entt::id_type TRANSFORM_CHANGED = "transform_changed"_hs;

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
		auto* transform = registry.try_get<LocalTransform>(child);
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
	auto& changed = registry.storage<entt::reactive>(TRANSFORM_CHANGED);

	// Deduplicate by root before propagating.
	std::unordered_set<entt::entity> roots;
	for (auto entity : changed)
	{
		auto current = entity;
		while (auto* parent = registry.try_get<Relation<ChildOf>>(current))
		{
			current = parent->target;
		}

		roots.insert(current);
	}

	changed.clear();

	for (auto root : roots)
	{
		auto& transform = registry.get<LocalTransform>(root);
		auto& global = registry.get<GlobalTransform>(root);
		global.matrix = transform.matrix;

		propagate_to_children(registry, global.matrix, root);
	}
}

} // anonymous namespace

void LocalTransform::on_construct(entt::registry& registry,
	const entt::entity entity)
{
	registry.emplace<GlobalTransform>(entity);
}

void TransformPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(TransformPlugin, HierarchyPlugin);
}

void TransformPlugin::build(Engine& engine)
{
	auto& registry = engine.registry<Main>();

	registry.storage<entt::reactive>(TRANSFORM_CHANGED)
		.on_construct<LocalTransform>()
		.on_update<LocalTransform>();

	OP_ADD_SYSTEM(Main, PostUpdate, update_global_transforms);
}

} // namespace engine
