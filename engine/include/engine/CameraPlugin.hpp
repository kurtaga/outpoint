#pragma once

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "math/Rectangle.hpp"
#include "math/Color.hpp"
#include "engine/Relation.hpp"
#include "engine/ViewPlugin.hpp"

namespace engine
{

class Engine;

struct Camera
{
	// Integer to allow negative values for ordering.
	int32_t order = 0;

	math::Color clearColor{};
};

struct ActiveCamera
{
};

struct RendersTo
{
};

template<>
struct RelationTraits<RendersTo>
{
	static constexpr bool multi_source = true;
};

// Set by BlitPlugin.
using Viewport = math::Rectangle<uint32_t>; // holds resolution

struct PerspectiveProjection
{
	float verticalFov = glm::radians(60.0f);

	float nearPlane = 0.1f; 
	// TODO: the projection is infinite reverse-Z, so there is no far plane.
	// Add a finite far plane here if a pass ever needs far culling.

	[[nodiscard]] glm::mat4 toMatrix(float aspectRatio) const;
};

struct ExtractedCamera
{
	int32_t order = 0;
};

struct CameraPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine