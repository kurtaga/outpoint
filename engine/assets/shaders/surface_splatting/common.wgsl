#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/quad.wgsl"

struct SurfaceSplattingParameters {
    minSize: f32,
    distanceSizeGrowthFactor: f32,
    depthThreshold: f32,
    falloff: f32,
}

fn point_clip_position(view: View, object: Object,
    parameters: SurfaceSplattingParameters,
    position: vec3f, corner: vec2f) -> vec4f {
    let positionRelativeToEye =
        (object.localToWorldLinear * vec4f(position, 1.0)).xyz +
        high_low_vec3_subtract(object.translation, view.translation);

    let positionViewSpace = (view.worldToViewLinear *
        vec4f(positionRelativeToEye, 1.0)).xyz;

    let radius = max(parameters.minSize,
        length(positionViewSpace) * parameters.distanceSizeGrowthFactor);

    return view.viewToClip *
        vec4f(positionViewSpace.xy + corner * radius, positionViewSpace.z, 1.0);
}

// Turns the quad into a disk.
fn discard_outside_disk(corner: vec2f) {
    if (dot(corner, corner) > 1.0) {
        discard;
    }
}

// Weight of disk's fragment.
fn disk_weight(corner: vec2f, falloff: f32) -> f32 {
    return exp(-falloff * dot(corner, corner));
}