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
    @location(1) uv: vec2f,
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

    let worldPosition = (model.localToCameraMatrix * vec4f(in.position, 1.0)).xyz;

    let toCamera = -view.forward;
    let right = normalize(cross(view.up, toCamera));
    let up = cross(toCamera, right);

    let dist = length(worldPosition);
    let targetSpacing = max(dist * 0.002, 1.25);
    let pixelSize = targetSpacing * view.focal.y / dist;
    let pointSize = clamp(pixelSize, 1.0, 64.0) * 0.5 * dist / view.focal.y;
    let offset = (right * corner.x + up * corner.y) * pointSize;
    let finalWorldPosition = worldPosition + offset;

    out.position = view.viewProjectionMatrix * vec4f(finalWorldPosition, 1.0);

    out.color = unpackRgba(in.color);

    out.uv = corner;

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    let d = max(abs(in.uv.x), abs(in.uv.y));
    let weight = 1.0 - d * d;
    return vec4f(in.color.rgb * weight, weight);
}
