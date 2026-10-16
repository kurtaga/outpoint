#pragma once

#include <any>
#include <span>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "math/Ray.hpp"
#include "math/Rectangle.hpp"
#include "engine/Type.hpp"

namespace engine
{

class Engine;

struct PickingSet
{
};

// TODO: all these components should maybe be context resources rather
// than components on the camera entity, as for multi touch there
// can be multiple instances?
// Position of pointer in the viewport.
// We name it "position" rather than "pixel" as it is not discrete.
struct PickPosition
{
	float x = 0.0;
	float y = 0.0;
};

struct PickRay
{
	math::Ray ray;

	operator const math::Ray&() const { return ray; }
};

struct PickHit
{
	entt::entity entity = entt::null;

	double t = 0.0; // PickHits get sorted by this value (depth along the ray)
	glm::dvec3 position{ 0.0 };

	std::any data; // can be used as a tag for what kind of hit as well
};

struct PickHits
{
	std::vector<PickHit> hits;
};


namespace picking
{

[[nodiscard]] inline glm::dvec2 viewport_to_ndc(const glm::dvec2& position,
	const math::Rectangle<std::uint32_t>& viewport)
{
	return glm::dvec2{
		2.0 * position.x / viewport.width - 1.0,
		1.0 - 2.0 * position.y / viewport.height,
	};
}

[[nodiscard]] inline glm::dvec2 pixel_to_ndc(const glm::uvec2& pixel,
	const math::Rectangle<std::uint32_t>& viewport)
{
	return viewport_to_ndc(glm::dvec2{ pixel.x + 0.5, pixel.y + 0.5 },
		viewport);
}

[[nodiscard]] inline glm::dvec3 ndc_to_view(const glm::dvec3& ndc,
	const glm::dmat4& clipToView)
{
	const glm::dvec4 position = clipToView * glm::dvec4{ ndc, 1.0 };

	return glm::dvec3{ position } / position.w; // homogeneous divide!
}

[[nodiscard]] inline math::Ray viewport_to_view_ray(const glm::dvec2& position,
	const math::Rectangle<std::uint32_t>& viewport,
	const glm::dmat4& clipToView)
{
	const glm::dvec3 nearPoint = ndc_to_view(
		glm::dvec3{ viewport_to_ndc(position, viewport), 1.0 }, clipToView);

	return math::Ray{ nearPoint, glm::normalize(nearPoint) };
}

template<typename PickHitDataType>
[[nodiscard]] inline const PickHit* first(std::span<const PickHit> hits)
{
	for (const PickHit& hit : hits)
	{
		if (std::any_cast<PickHitDataType>(&hit.data))
		{
			return &hit;
		}
	}

	return nullptr;
}

} // namespace picking

struct PickingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine