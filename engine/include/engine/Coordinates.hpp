#pragma once

#include <glm/glm.hpp>

namespace engine::coords
{

// Engine coordinate system is right-handed, Y-up.
// The same convention is used by glTF.
// X: right,
// Y: up,
// -Z: forward (into the screen).

// Below are right-handed rotations using the right-hand rule.

// (x, y, z) becomes (x, -z, y).
inline const glm::dmat4 Y_UP_TO_Z_UP{
    1,  0,  0, 0, // column 0
    0,  0,  1, 0, // column 1
    0, -1,  0, 0, // column 2
    0,  0,  0, 1  // column 3
};

// (x, y, z) becomes (x, z, -y).
inline const glm::dmat4 Z_UP_TO_Y_UP{
    1,  0,  0, 0,
    0,  0, -1, 0,
    0,  1,  0, 0,
    0,  0,  0, 1
};

} // namespace engine::coords
