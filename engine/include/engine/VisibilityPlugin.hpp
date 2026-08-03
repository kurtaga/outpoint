#pragma once

#include <vector>

#include <entt/entt.hpp>

#include "math/Aabb.hpp"
#include "engine/RenderLayers.hpp"

namespace engine
{

class Engine;

struct Bounds
{
	math::Aabb aabb;
};

// TODO: bounds hierarchy propagation.
struct GlobalBounds
{
	math::Aabb aabb;
};

struct VisibilityClass
{
	entt::id_type id = 0;
};

// TODO: possibly rename to CustomCulled and system to cull.
// Tag for the entity to be excluded from the cull system.
// For example cesium-native already does its own internal culling.
struct CustomVisibilityCheck
{
};

struct Hidden
{
};

struct VisibilitySet
{
};

struct VisibleEntities
{
	entt::dense_map<entt::id_type, std::vector<entt::entity>> entities;

	std::vector<entt::entity>& operator[](entt::id_type visibilityClass)
	{
		return entities[visibilityClass];
	}

};

struct RenderVisibleEntities
{
	entt::dense_map<entt::id_type, std::vector<entt::entity>> entities;

	std::vector<entt::entity>& operator[](entt::id_type visibilityClass)
	{
		return entities[visibilityClass];
	}

};

namespace visibility
{

RenderLayers layers_of(entt::registry& registry, entt::entity entity);

} // namespace visibility

struct VisibilityPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine