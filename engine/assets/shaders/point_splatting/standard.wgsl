#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/quad.wgsl"
#include "engine://shaders/common/point.wgsl"
#include "engine://shaders/common/utils.wgsl"

struct PointSplattingParameters {
    minSize: f32,
    distanceSizeGrowthFactor: f32,
}

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> parameters: PointSplattingParameters;
@group(1) @binding(0) var<storage, read> object: Object;
@group(2) @binding(0) var<storage, read> points: array<Point>;

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32) -> VertexOutput {
    let point: Point = points[vertexIndex / QUAD_VERTEX_COUNT];
    let corner: vec2f = QUAD_VERTICES[vertexIndex % QUAD_VERTEX_COUNT];

    let eyeRelativePosition: vec3f =
        (object.localToWorldLinear * vec4f(point.position, 1.0)).xyz +
        high_low_vec3_subtract(object.translation, view.translation);

    // As position is relative to eye, we do not need translation,
    // only linear part of view matrix to get the position to view space.
    let viewPosition: vec3f = (view.worldToViewLinear *
        vec4f(eyeRelativePosition, 1.0)).xyz;

    let halfSide: f32 = max(parameters.minSize,
        length(viewPosition) * parameters.distanceSizeGrowthFactor);

    var out: VertexOutput;
    // Position in clip space.
    out.position = view.viewToClip *
        vec4f(viewPosition.xy +
            corner * halfSide, viewPosition.z, 1.0);
    out.color = unpack4x8unorm(point.packedColor);

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    // COLOR_0 is linear (glTF), the target isn't sRGB.
    return vec4f(linear_to_srgb(in.color.rgb), in.color.a);
}