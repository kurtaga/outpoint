#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>

namespace engine
{

class Engine;

struct Transform
{
	glm::dmat4 matrix{ 1.0 };

	static void on_construct(entt::registry& registry,
		const entt::entity entity);
};

struct GlobalTransform
{
	glm::dmat4 matrix{ 1.0 };
};

struct TransformPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
