#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/utils.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(1) @binding(0) var<storage, read> object: Object;

// Quad corners for billboards.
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
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32, in: VertexInput)
-> @builtin(position) vec4f {
    let corner = QUAD_CORNERS[vertexIndex % 6];

    // Rotate/scale the local point, then place it relative to the eye. The
    // large object and eye positions cancel in the high/low subtraction, so no
    // absolute world coordinate is ever built in f32 (relative-to-eye).
    let rotated = (object.localToWorldRotationScale * vec4f(in.position, 1.0)).xyz;
    let relativeTranslation = rotated + relative_translation(
        object.positionHigh, object.positionLow,
        view.positionHigh, view.positionLow);

    // Billboard: view-aligned quad.
    let toCamera = -view.forward;
    let right = normalize(cross(view.up, toCamera));
    let up = cross(toCamera, right);

    // Point size: base + gentle distance scaling so far points stay visible.
    let dist = length(relativeTranslation);
    let pointSize = 0.05 + dist * 0.001;
    let cornerOffset = (right * corner.x + up * corner.y) * pointSize;
    let finalPosition = relativeTranslation + cornerOffset;

    return view.viewToClip * (view.worldToViewRotation * vec4f(finalPosition, 1.0));
}
