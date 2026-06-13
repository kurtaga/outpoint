struct CameraUniform
{
    width: u32,
    height: u32,

    near: f32,
    far: f32,

    fov_y: f32, // radians
    focalLength: vec2f,

    position: vec3f,

    view: mat4x4f,
    inverse_view: mat4x4f,
    proj: mat4x4f,
    inverse_proj: mat4x4f,
    viewProjection: mat4x4f,
    inverseViewProjection: mat4x4f,

    forward: vec3f,
    up: vec3f,
}