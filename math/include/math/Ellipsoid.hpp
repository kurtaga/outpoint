#pragma once

#include <optional>

#include <glm/glm.hpp>

namespace math
{

struct Ray;

struct Ellipsoid
{
	static const Ellipsoid WGS84;

	glm::dvec3 semiAxes{ 1.0 };

	Ellipsoid() = default;

	Ellipsoid(double x, double y, double z);

	explicit Ellipsoid(const glm::dvec3& semiAxes);

	// TODO: understand more math around this.

	// Gives you the normal of the ellipsoid you would get
	// by uniformly scaling semiAxes until its surface
	// passes through the point.
	// Aka the normal of a point geocentrically (not geodetically)
	// projected on to the ellipsoid.
	glm::dvec3 normalAt(const glm::dvec3& point) const;

	std::optional<double> intersect(const Ray& ray) const;
};

} // namespace math
