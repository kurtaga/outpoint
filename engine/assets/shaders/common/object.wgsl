struct Object {
    translationHigh: vec3f,
    _pad0: f32,
    translationLow: vec3f,
    _pad1: f32,
    // Possibly rename to 3d or something, or linear.
    localToWorldLinear: mat4x4f,
    _pad: array<vec4f, 10>, // padded to 256 bytes
}
