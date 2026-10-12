#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>

namespace engine
{

class Engine;

struct LocalTransform
{
	// Multiplying by this matrix transforms into parent space or
	// world space, if entity has no parent.
	glm::dmat4 localToParent{ 1.0 };

	[[nodiscard]] glm::dvec3 position() const
	{
		return glm::dvec3{ localToParent[3] };
	}

	void setPosition(const glm::dvec3& position)
	{
		localToParent[3] = glm::dvec4(position, 1.0);
	}
};

struct WorldTransform
{
	glm::dmat4 localToWorld{ 1.0 };
};

using namespace entt::literals;
constexpr entt::id_type WORLD_TRANSFORM_CHANGED = "world_transform_changed"_hs;

struct TransformPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine