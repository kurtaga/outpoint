#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/utils.wgsl"

// Quad-local corner in [-1, 1] for a billboard vertex (two triangles). The
// fragment carries this to carve a round splat and weight it.
fn quad_vertex(vertexIndex: u32) -> vec2f {
    const QUAD_VERTICES = array<vec2f, 6>(
        vec2f(-1.0, -1.0),
        vec2f( 1.0, -1.0),
        vec2f(-1.0,  1.0),
        vec2f( 1.0, -1.0),
        vec2f( 1.0,  1.0),
        vec2f(-1.0,  1.0),
    );
    return QUAD_VERTICES[vertexIndex % 6];
}

fn billboard_vertex_position(view: View, object: Object,
    localPosition: vec3f, quadVertex: vec2f,
    billboardSizeBase: f32, billboardSizeScale: f32) -> vec4f {
    let centerPosition =
        (object.localToWorldRotationScale * vec4f(localPosition, 1.0)).xyz +
        relative_translation(object.positionHigh, object.positionLow,
            view.positionHigh, view.positionLow);

    // Billboard basis.
    let billboardNormal = -view.forward;
    let billboardRight = normalize(cross(view.up, billboardNormal));
    let billboardUp = cross(billboardNormal, billboardRight);
    let billboardBasis = mat2x3f(billboardRight, billboardUp);

    // Billboard size (distance scaling).
    let distanceToEye = length(centerPosition);
    let billboardSize = billboardSizeBase + distanceToEye * billboardSizeScale;

    let vertexPosition =
        centerPosition + billboardBasis * quadVertex * billboardSize;
    let vertexViewPosition =
        view.worldToViewRotation * vec4f(vertexPosition, 1.0);
    return view.viewToClip * vertexViewPosition;
}
