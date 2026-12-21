#include "engine://shaders/surface_splatting/common.wgsl"
#include "engine://shaders/common/utils.wgsl"
#include "engine://shaders/common/point.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> parameters: SurfaceSplattingParameters;
@group(0) @binding(2) var depthTexture: texture_depth_2d;
@group(1) @binding(0) var<storage, read> object: Object;
@group(2) @binding(0) var<storage, read> points: array<Point>;

struct VertexOutput {
    @builtin(position) @invariant position: vec4f,
    @location(0) color: vec4f,
    @location(1) corner: vec2f,
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32) -> VertexOutput {
    let point: Point = points[vertexIndex / QUAD_VERTEX_COUNT];
    let corner: vec2f = QUAD_VERTICES[vertexIndex % QUAD_VERTEX_COUNT];

    var out: VertexOutput;
    out.position = point_clip_position(view, object, parameters,
        point.position, corner);
    out.color = unpack4x8unorm(point.packedColor);
    out.corner = corner;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    discard_outside_disk(in.corner);

    let pixel: vec2i = vec2i(floor(in.position.xy));
    let nearestLinearDepth: f32 = linearize_reversed_z_depth(
        textureLoad(depthTexture, pixel, 0), view.nearPlane);
    let fragmentLinearDepth: f32 =
        linearize_reversed_z_depth(in.position.z, view.nearPlane);

    // Only points within the depth threshold count as the same surface.
    if (fragmentLinearDepth >
        nearestLinearDepth * (1.0 + parameters.depthThreshold)) {
        discard;
    }

    let weight: f32 = disk_weight(in.corner, parameters.falloff);

    return vec4f(in.color.rgb * weight, weight);
}