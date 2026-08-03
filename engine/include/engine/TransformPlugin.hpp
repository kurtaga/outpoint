#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>

namespace engine
{

class Engine;

struct LocalTransform
{
	glm::dmat4 matrix{ 1.0 };

	[[nodiscard]] glm::dvec3 position() const
	{
		return glm::dvec3{ matrix[3] };
	}

	void setPosition(const glm::dvec3& position)
	{
		matrix[3] = glm::dvec4(position, 1.0);
	}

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
