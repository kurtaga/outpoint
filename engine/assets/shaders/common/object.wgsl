struct Object {
    positionHigh: vec3f,
    _pad0: f32,
    positionLow: vec3f,
    _pad1: f32,
    localToWorldRotationScale: mat4x4f,
    _pad: array<vec4f, 10>, // padded to 256 bytes
}
