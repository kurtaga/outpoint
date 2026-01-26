struct ViewUniforms {
    viewMatrix: mat4x4f,
    projectionMatrix: mat4x4f,
    viewProjectionMatrix: mat4x4f,
    inverseViewMatrix: mat4x4f,
    inverseProjectionMatrix: mat4x4f,

    position: vec3f,
    _pad0: f32,
    forward: vec3f,
    _pad1: f32,
    up: vec3f,
    _pad2: f32,

    near: f32,
    far: f32,
    _pad3: f32,
    _pad4: f32,

    width: u32,
    height: u32,
    _pad5: u32,
    _pad6: u32,
}
