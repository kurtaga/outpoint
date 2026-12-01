#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>

namespace engine
{

class Engine;

// TODO: think about better organization for
// world and other coordinate systems conventions.
constexpr glm::dvec3 WORLD_UP{ 0.0, 0.0, 1.0 };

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

	[[nodiscard]] glm::dmat3 rotation() const
	{
		return glm::dmat3{ localToParent };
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