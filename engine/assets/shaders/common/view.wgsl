struct View {
    viewMatrix: mat4x4f,
    projectionMatrix: mat4x4f,
    viewProjectionMatrix: mat4x4f,
    inverseViewMatrix: mat4x4f,
    inverseProjectionMatrix: mat4x4f,
    inverseViewProjectionMatrix: mat4x4f,

    position: vec3f,
    _pad0: f32,
    forward: vec3f,
    _pad1: f32,
    up: vec3f,
    _pad2: f32,

    nearPlane: f32,
    farPlane: f32,
    _pad3: f32,
    _pad4: f32,

    width: u32,
    height: u32,
    _pad5: f32,
    _pad6: f32,

    focalLength: vec2f,
    _pad7: f32,
    _pad8: f32,
}