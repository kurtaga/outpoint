#include "engine/Wireframe.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

#include <glm/glm.hpp>



namespace engine::wireframe
{

namespace // anonymous
{

// Which side of the center a corner sits on, per axis. Corners are indexed as
// (x ? 4 : 0) | (y ? 2 : 0) | (z ? 1 : 0), a set bit picking the positive side.
// BOX_EDGES below depends on this ordering.
constexpr glm::dvec3 corner_sign(const std::size_t corner)
{
	return glm::dvec3{
		(corner & 4) ? 1.0 : -1.0,
		(corner & 2) ? 1.0 : -1.0,
		(corner & 1) ? 1.0 : -1.0,
	};
}

// The 12 edges are exactly the corner pairs differing in a single bit. Purely
// topological, so it serves any shape with a box's connectivity: a frustum is
// one, with the z bit picking the near or far plane instead of a side.
constexpr std::array<std::pair<int, int>, 12> BOX_EDGES{ {
	{ 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, // along z
	{ 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, // along y
	{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }, // along x
} };

std::array<Line, 12> box_lines(const std::array<glm::dvec3, 8>& corners,
	math::Color color)
{
	std::array<Line, 12> edges{};
	for (std::size_t edge = 0; edge < BOX_EDGES.size(); edge++)
	{
		const auto [from, to] = BOX_EDGES[edge];
		edges[edge] = Line{ corners[from], corners[to], color };
	}

	return edges;
}

} // anonymous namespace

std::array<Line, 12> obb(const math::Obb<double>& box, math::Color color)
{
	// Already world space, so the corners go straight through. The half axes
	// carry direction, hence a matrix product rather than per component.
	std::array<glm::dvec3, 8> corners{};
	for (std::size_t corner = 0; corner < corners.size(); corner++)
	{
		corners[corner] = box.center + box.halfAxesBasis * corner_sign(corner);
	}

	return box_lines(corners, color);
}

std::array<Line, 12> frustum(const glm::dmat4& localToWorld,
	const double verticalFov, const double aspectRatio,
	const double nearDistance, const double farDistance, math::Color color)
{
	const double tanHalfFov = std::tan(0.5 * verticalFov);

	std::array<glm::dvec3, 8> corners{};
	for (std::size_t corner = 0; corner < corners.size(); corner++)
	{
		const glm::dvec3 sign = corner_sign(corner);

		// The z bit selects the plane rather than a side, so the two "along z"
		// edge groups connect near to far.
		const double distance = sign.z < 0.0 ? nearDistance : farDistance;

		const double halfHeight = distance * tanHalfFov;
		const double halfWidth = halfHeight * aspectRatio;

		// View space looks down -z, so the plane sits at negative distance.
		corners[corner] = glm::dvec3{ localToWorld * glm::dvec4{
			sign.x * halfWidth, sign.y * halfHeight, -distance, 1.0 } };
	}

	return box_lines(corners, color);
}

} // namespace engine::wireframe