#pragma once

#include <glm/glm.hpp>

namespace tiles3d::coords
{

// Cesium uses Z-up (ECEF), our engine uses Y-up.
// These matrices convert between the two conventions.

// Z-up to Y-up: swaps Y and Z axes.
//   x' = x
//   y' = z
//   z' = -y
inline constexpr glm::dmat4 Z_UP_TO_Y_UP{
	1.0,  0.0,  0.0, 0.0,
	0.0,  0.0, -1.0, 0.0,
	0.0,  1.0,  0.0, 0.0,
	0.0,  0.0,  0.0, 1.0
};

// Y-up to Z-up: inverse of Z_UP_TO_Y_UP.
//   x' = x
//   y' = -z
//   z' = y
inline constexpr glm::dmat4 Y_UP_TO_Z_UP{
	1.0,  0.0, 0.0, 0.0,
	0.0,  0.0, 1.0, 0.0,
	0.0, -1.0, 0.0, 0.0,
	0.0,  0.0, 0.0, 1.0
};

} // namespace tiles3d::coords
