#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/utils.wgsl"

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

fn kernel_vertex_position(view: View, object: Object, localPosition: vec3f,
    quadVertex: vec2f, size: f32, distanceSizeGrowth: f32) -> vec4f {
    let centerPosition =
        (object.localToWorldRotationScale * vec4f(localPosition, 1.0)).xyz +
        relative_translation(object.positionHigh, object.positionLow,
            view.positionHigh, view.positionLow);

    let billboardNormal = -view.forward;
    let billboardRight = normalize(cross(view.up, billboardNormal));
    let billboardUp = cross(billboardNormal, billboardRight);

    let distanceToEye = length(centerPosition);
    let radius = size + distanceToEye * distanceSizeGrowth;

    let vertexPosition = centerPosition +
        (billboardRight * quadVertex.x + billboardUp * quadVertex.y) * radius;

    return view.viewToClip *
        (view.worldToViewRotation * vec4f(vertexPosition, 1.0));
}

fn kernel_clip(quadVertex: vec2f) {
#if defined KERNEL_SQUARE
    // NOTE: explicitly define, for clarity purposes.
    // Nothing to discard.
#elif defined KERNEL_DISK
    if (dot(quadVertex, quadVertex) > 1.0) {
        discard;
    }
#else
#error "Point kernel shape not defined"
#endif
}

fn kernel_weight(quadVertex: vec2f, falloff: f32) -> f32 {
    return exp(-falloff * dot(quadVertex, quadVertex));
}