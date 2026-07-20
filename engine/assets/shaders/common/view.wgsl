  struct View {
    translationHigh: vec3f,
    _pad0: f32,
    translationLow: vec3f,
    _pad1: f32,

    worldToViewLinear: mat4x4f, // rotation only view matrix
    viewToClip: mat4x4f, // projection matrix

    forward: vec3f,
    _pad2: f32,
    up: vec3f,
    _pad3: f32,

    nearPlane: f32,
    _padFar: f32,
    _pad4: vec2f,

    width: u32,
    height: u32,
    _pad5: vec2f,

    focalLengthPixels: vec2f,
    _pad6: vec2f,
}