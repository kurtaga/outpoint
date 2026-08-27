#include "engine://shaders/common/high_low_vec3.wgsl"

struct Object {
    translation: HighLowVec3,
    // Possibly rename to 3d or something, or linear.
    localToWorldLinear: mat4x4f,
    _pad: array<vec4f, 10>, // padded to 256 bytes
}
