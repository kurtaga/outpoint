#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/utils.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(1) @binding(0) var<storage, read> object: Object;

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
fn vertex(@builtin(vertex_index) vertexIndex: u32, in: VertexInput) -> VertexOutput {
    var out: VertexOutput;

    let corner = QUAD_CORNERS[vertexIndex % 6];

    // Rotate/scale the local point, then place it relative to the eye. The
    // large object and eye positions cancel in the high/low subtraction, so no
    // absolute world coordinate is ever built in f32 (relative-to-eye).
    let rotated = (object.localToWorldRotationScale * vec4f(in.position, 1.0)).xyz;
    let eyeRelativePosition = rotated + translation_relative_to_eye(
        object.positionHigh, object.positionLow,
        view.positionHigh, view.positionLow);

    // Billboard: view-aligned quad.
    let toCamera = -view.forward;
    let right = normalize(cross(view.up, toCamera));
    let up = cross(toCamera, right);

    // Point size: base + gentle distance scaling so far points stay visible.
    let dist = length(eyeRelativePosition);
    let basePointSize = 0.05;
    let distanceScale = 0.001;
    let pointSize = basePointSize + dist * distanceScale;
    let offset = (right * corner.x + up * corner.y) * pointSize;
    let finalPosition = eyeRelativePosition + offset;

    out.position = view.viewToClip * (view.worldToViewRotation * vec4f(finalPosition, 1.0));
    out.color = unpackRgba(in.color);

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    return in.color;
}
