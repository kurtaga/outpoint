#pragma once

#include <glm/glm.hpp>

#include "engine/Engine.hpp"

namespace engine
{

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

struct TransformPlugin
{
	void build(Engine& engine)
	{
	}
};

} // namespace engine
