#include "../common/view_uniforms.wgsl"

struct PointCloudModel {
    localToCameraMatrix: mat4x4f,
}

struct PointCloudMaterial {
    pointSpacingMeters: f32,
    _pad0: f32,
    _pad1: f32,
    _pad2: f32,
}

@group(0) @binding(0) var<uniform> view: PerView;
@group(1) @binding(0) var<uniform> model: PointCloudModel;
@group(2) @binding(0) var<uniform> material: PointCloudMaterial;

// Quad corners for point billboards.
const QUAD_CORNERS = array<vec2f, 6>(
    vec2f(-1.0, -1.0),
    vec2f( 1.0, -1.0),
    vec2f(-1.0,  1.0),
    vec2f( 1.0, -1.0),
    vec2f( 1.0,  1.0),
    vec2f(-1.0,  1.0),
);

struct VertexInput {
    @location(0) position: vec3f,
    @location(1) color: u32,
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
fn vs_main(@builtin(vertex_index) vertexIndex: u32, in: VertexInput) -> VertexOutput {
    var out: VertexOutput;

    let corner = QUAD_CORNERS[vertexIndex % 6];

    // Transform point to camera-relative world space.
    let worldPosition = (model.localToCameraMatrix * vec4f(in.position, 1.0)).xyz;

    // Billboard: view-aligned quad.
    // In camera-relative space, camera is at origin.
    let toCamera = -view.forward;
    let right = normalize(cross(view.up, toCamera));
    let up = cross(toCamera, right);

    // Point size: base + distance scaling.
    let dist = length(worldPosition);
    let basePointSize = 0.05;
    let clodFactor = 0.001;
    let pointSize = basePointSize + dist * clodFactor;
    let offset = (right * corner.x + up * corner.y) * pointSize;
    let finalWorldPosition = worldPosition + offset;

    out.position = view.viewProjectionMatrix * vec4f(finalWorldPosition, 1.0);
    out.color = unpackRgba(in.color);

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    return in.color;
}
