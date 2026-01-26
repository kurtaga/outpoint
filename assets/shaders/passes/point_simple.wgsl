#include "../uniforms/per_view_data.wgsl"
#include "../uniforms/per_draw_data.wgsl"

@group(0) @binding(0) var<uniform> perView: PerViewData;
@group(1) @binding(0) var<uniform> perDraw: PerDrawData;

// Hardcoded quad vertices - no vertex buffer needed.
const QUAD_CORNERS = array<vec2f, 6>(
    vec2f(-1.0, -1.0),
    vec2f( 1.0, -1.0),
    vec2f(-1.0,  1.0),
    vec2f( 1.0, -1.0),
    vec2f( 1.0,  1.0),
    vec2f(-1.0,  1.0),
);

struct VertexInput {
    // Per-instance (point data)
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

    // Get quad corner from hardcoded array
    let corner = QUAD_CORNERS[vertexIndex % 6];

    // Transform point to world space
    let worldPosition = (perDraw.worldMatrix * vec4f(in.position, 1.0)).xyz;

    // Billboard: view-aligned quad (all billboards face camera direction)
    // In camera-relative space, camera is at origin, so we use -forward.
    let toCamera = -perView.forward;
    let right = normalize(cross(perView.up, toCamera));
    let up = cross(toCamera, right);

    // Point size
    let pointSize = 0.75;
    let offset = (right * corner.x + up * corner.y) * pointSize;
    let finalWorldPosition = worldPosition + offset;

    // Project to clip space
    out.position = perView.viewProjectionMatrix * vec4f(finalWorldPosition, 1.0);
    out.color = unpackRgba(in.color);

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    return in.color;
}
