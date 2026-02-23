#pragma once

#include <unordered_set>

#include <glm/glm.hpp>

#include "engine/Engine.hpp"
#include "engine/HierarchyPlugin.hpp"

namespace engine
{

using namespace entt::literals;

struct GlobalTransform
{
	glm::dmat4 matrix{ 1.0 };
};

struct Transform
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		auto& transform = registry.get<Transform>(entity);

		registry.emplace<GlobalTransform>(entity,
			GlobalTransform{ .matrix = transform.matrix });
	}

	glm::dmat4 matrix{ 1.0 };
};

namespace // anonymous
{

void propagate_children(entt::registry& registry,
	const glm::dmat4& parentGlobal, entt::entity parent)
{
	auto* relationTarget =
		registry.try_get<RelationTarget<ChildOf>>(parent);
	if (!relationTarget)
	{
		return;
	}

	for (auto child : relationTarget->sources)
	{
		auto* transform = registry.try_get<Transform>(child);
		if (!transform)
		{
			continue;
		}

		auto& global = registry.get_or_emplace<GlobalTransform>(child);
		global.matrix = parentGlobal * transform->matrix;

		propagate_children(registry, global.matrix, child);
	}
}

void propagate_transforms(World& world)
{
	auto& registry = world.registry();
	auto& changed = registry.ctx()
		.get<entt::reactive_mixin<entt::storage<void>>>
		("transform_changed"_hs);

	// Deduplicate by root before propagating.
	std::unordered_set<entt::entity> roots;

	for (auto entity : changed)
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

	changed.clear();

	for (auto root : roots)
	{
		auto& transform = registry.get<Transform>(root);
		auto& global = registry.get<GlobalTransform>(root);
		global.matrix = transform.matrix;

		propagate_children(registry, global.matrix, root);
	}
}

} // anonymous namespace

struct TransformPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<HierarchyPlugin>() &&
			"TransformPlugin requires HierarchyPlugin");
	}

	void build(Engine& engine)
	{
		auto& registry = engine.main().registry();

		auto& changed = registry.ctx()
			.emplace_as<entt::reactive_mixin<entt::storage<void>>>
			("transform_changed"_hs);
		changed.bind(registry);
		changed.on_construct<Transform>();
		changed.on_update<Transform>();

		engine.scheduler().addSystem<Stage::PostUpdate>([&engine]()
			{
				propagate_transforms(engine.main());
			});
	}
};

} // namespace engine
