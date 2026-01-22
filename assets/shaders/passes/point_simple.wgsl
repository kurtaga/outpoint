// Simple point cloud shader.
// Renders points as camera-facing billboard quads using instancing.

// Per-frame data (group 0) - bound once per view
struct PerFrameData {
    viewMatrix: mat4x4f,
    projectionMatrix: mat4x4f,
    viewProjectionMatrix: mat4x4f,
    cameraPosition: vec3f,
}

// Per-draw data (group 1) - bound per object
struct PerDrawData {
    modelMatrix: mat4x4f,
}

@group(0) @binding(0) var<uniform> perFrame: PerFrameData;
@group(1) @binding(0) var<uniform> perDraw: PerDrawData;

struct VertexInput {
    // Per-vertex (quad corner)
    @location(0) corner: vec2f,
    // Per-instance (point data)
    @location(1) position: vec3f,
    @location(2) color: u32,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
}

fn unpackRgba(c: u32) -> vec4f {
    let r = f32((c      ) & 0xFFu) / 255.0;
    let g = f32((c >>  8) & 0xFFu) / 255.0;
    let b = f32((c >> 16) & 0xFFu) / 255.0;
    let a = f32((c >> 24) & 0xFFu) / 255.0;
    return vec4f(r, g, b, a);
}

@vertex
fn vs_main(in: VertexInput) -> VertexOutput {
    var out: VertexOutput;

    // Transform point to world space
    let worldPosition = (perDraw.modelMatrix * vec4f(in.position, 1.0)).xyz;

    // Billboard: camera-facing quad in world space
    let toCamera = normalize(perFrame.cameraPosition - worldPosition);
    let worldUp = vec3f(0.0, 1.0, 0.0);
    let right = normalize(cross(worldUp, toCamera));
    let up = cross(toCamera, right);

    // Point size
    let pointSize = 0.05;
    let offset = (right * in.corner.x + up * in.corner.y) * pointSize;
    let finalWorldPosition = worldPosition + offset;

    // Project to clip space
    out.position = perFrame.viewProjectionMatrix * vec4f(finalWorldPosition, 1.0);
    out.color = unpackRgba(in.color);

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    return in.color;
}
