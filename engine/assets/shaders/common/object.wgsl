struct ObjectGpu {
    localToWorldMatrix: mat4x4f,
    _pad: array<vec4f, 12>, // padded to 256 bytes
}
