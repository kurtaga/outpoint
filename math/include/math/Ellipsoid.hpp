#pragma once

#include <optional>

#include <glm/glm.hpp>

#include "math/Ray.hpp"

namespace math
{

struct Ellipsoid
{
	glm::dvec3 semiAxes{ 1.0 };

	Ellipsoid() = default;

	Ellipsoid(double x, double y, double z)
		: semiAxes(x, y, z)
	{
	}

	explicit Ellipsoid(const glm::dvec3& semiAxes)
		: semiAxes(semiAxes)
	{
	}

	// TODO: understand more math around this.

	// Gives you the normal of the ellipsoid you would get
	// by uniformly scaling semiAxes until its surface
	// passes through the point.
	// Aka the normal of a point geocentrically (not geodetically)
	// projected on to the ellipsoid.
	glm::dvec3 normalAt(const glm::dvec3& point) const
	{
		return glm::normalize(point / (semiAxes * semiAxes));
	}

	std::optional<double> intersect(const Ray& ray) const
	{
		// Transform into the space where the ellipsoid becomes the unit sphere.
		const glm::dvec3 unitSphereOrigin = ray.origin / semiAxes;
		const glm::dvec3 unitSphereDirection = ray.direction / semiAxes;

		// Solve unit sphere intersection:
		// a*t^2 + b*t + c = 0 for t.
		const double a = glm::dot(unitSphereDirection, unitSphereDirection);
		const double b = 2.0 * glm::dot(unitSphereOrigin, unitSphereDirection);
		const double c = glm::dot(unitSphereOrigin, unitSphereOrigin) - 1.0;

		const double D = b * b - 4.0 * a * c;
		if (D < 0.0)
		{
			return std::nullopt; // miss
		}

		double sqrtD = glm::sqrt(D);

		double t = (-b - sqrtD) / (2.0 * a);
		if (t < 0.0)
		{
			t = (-b + sqrtD) / (2.0 * a);
		}
		if (t < 0.0)
		{
			return std::nullopt; // ellipsoid behind origin
		}

		return t;
	}
};

} // namespace math