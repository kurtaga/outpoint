#pragma once

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "engine/Relation.hpp"
#include "engine/ViewPlugin.hpp"
#include "math/Color.hpp"
#include "math/Rectangle.hpp"

namespace engine
{

class Engine;

struct Camera
{
	// Integer to allow negative values for ordering.
	std::int32_t order = 0;

	math::Color clearColor{};

	// NOTE: should not be set by the user.
	// Resolved viewport, in pixels.
	// Written by CompositePlugin or UiPlugin.
	math::Rectangle<std::uint32_t> pixelViewport{};
};

struct ActiveCamera
{
};

// Relation tag.
struct RendersTo
{
};

template<>
struct RelationTraits<RendersTo>
{
	static constexpr bool multi_source = true;
};

struct PerspectiveProjection
{
	float verticalFov = glm::radians(60.0f);

	float nearPlane = 0.1f;
	// TODO: the projection is infinite reverse-Z, so there is no far plane.
	// Add a finite far plane here if a pass ever needs far culling.

	// Aspect ratio is property of the surface you're projecting onto,
	// thus it is not a member field in here.
	[[nodiscard]] glm::mat4 toMatrix(float aspectRatio) const;
};

struct ExtractedCamera
{
	std::int32_t order = 0;
};

struct CameraPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
