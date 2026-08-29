#pragma once

#include <variant>
#include <vector>

#include <entt/entt.hpp>

#include "math/Aabb.hpp"
#include "math/Obb.hpp"
#include "engine/RenderLayers.hpp"
#include "engine/Relation.hpp"

namespace engine
{

class Engine;

struct LocalBounds
{
	// TODO: since we are planet-scale, we can not safely store
	// bounds in only floats. For example a 3D tile's OBB might
	// bound something planet-scale. But since OBB is double,
	// the variant is already big enough to store double AABB,
	// so making it float would just lose precision with
	// no memory gains. But we do it anyway for ergonomics at call site?
	std::variant<math::Aabb<float>, math::Obb<double>> volume;
};

struct WorldBounds
{
	// TODO: better understand why in world bounds AABB makes no sense,
	// in mathematical sense (we transform it, so it becomes oriented...?).
	// Just nail it mathematically because I think it is important to
	// understand.
	// I believe it is also performant reasons,
	// transforming AABB's 8 corners is more work.
	math::Obb<double> volume;
};

// struct WorldBounds

struct VisibilityClass
{
	entt::id_type id = 0;
};

struct VisibilityGroup
{
};

// Relation tag.
struct InVisibilityGroup
{
};

template<>
struct RelationTraits<InVisibilityGroup>
{
	// One visibility group can reference many cameras (e.g. stereo eyes).
	static constexpr bool multi_source = true;
};


// TODO: possibly rename to CustomCulled and system to cull.
// Tag for the entity to be excluded from the cull system.
// For example cesium-native already does its own internal culling.
struct HasCustomVisibilityCheck
{
};

// TODO: properly propagate visibility or make it an opt-in.
struct IsHidden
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

struct ViewVisibleEntities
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

bool is_hidden(entt::registry& registry, entt::entity entity);

} // namespace visibility

struct VisibilityPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine