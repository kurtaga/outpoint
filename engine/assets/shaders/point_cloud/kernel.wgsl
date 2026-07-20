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
    quadVertex: vec2f, kernelSize: f32,
    kernelDistanceSizeGrowth: f32) -> vec4f {
    let centerPosition =
        (object.localToWorldLinear * vec4f(localPosition, 1.0)).xyz +
        relative_translation(object.translationHigh, object.translationLow,
            view.translationHigh, view.translationLow);

    let kernelNormal = -view.forward;
    let kernelRight = normalize(cross(view.up, kernelNormal));
    let kernelUp = cross(kernelNormal, kernelRight);

    let distanceToEye = length(centerPosition);
    let radius = kernelSize + distanceToEye * kernelDistanceSizeGrowth;

    let vertexPosition = centerPosition +
        (kernelRight * quadVertex.x + kernelUp * quadVertex.y) * radius;

    return view.viewToClip *
        (view.worldToViewLinear * vec4f(vertexPosition, 1.0));
}

fn kernel_discard(quadVertex: vec2f) {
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