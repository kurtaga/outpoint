#include "math/Ellipsoid.hpp"

#include <glm/glm.hpp>

#include "math/Ray.hpp"

namespace math
{

const Ellipsoid Ellipsoid::WGS84{ 6378137.0, 6378137.0, 6356752.314245 };

Ellipsoid::Ellipsoid(double x, double y, double z)
	: semiAxes(x, y, z)
{
}

Ellipsoid::Ellipsoid(const glm::dvec3& semiAxes)
	: semiAxes(semiAxes)
{
}

glm::dvec3 Ellipsoid::normalAt(const glm::dvec3& point) const
{
	return glm::normalize(point / (semiAxes * semiAxes));
}

std::optional<double> Ellipsoid::intersect(const Ray& ray) const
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

} // namespace math
