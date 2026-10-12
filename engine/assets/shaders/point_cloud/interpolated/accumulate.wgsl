#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/settings.wgsl"
#include "engine://shaders/common/render_frame.wgsl"

@group(0) @binding(0) var<uniform> frame: RenderFrame;
@group(0) @binding(1) var<uniform> view: View;
@group(0) @binding(2) var<uniform> settings: PointCloudSettings;
@group(1) @binding(0) var<storage, read> object: Object;
@group(2) @binding(0) var depthTexture: texture_depth_2d;

struct VertexInput {
    @builtin(vertex_index) vertexIndex: u32,
    @location(0) position: vec3f,
    @location(1) packedColor: u32,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
    @location(1) quadVertex: vec2f,
}

@vertex
fn vertex(in: VertexInput) -> VertexOutput {
    var out: VertexOutput;
    out.position = kernel_vertex_position(view, object, in.position,
        quad_vertex(in.vertexIndex), settings.kernelSize,
        settings.kernelDistanceSizeGrowth);
    out.color = unpack4x8unorm(in.packedColor);
    out.quadVertex = quad_vertex(in.vertexIndex);;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    kernel_discard(in.quadVertex);
    let pixel = vec2i(floor(in.position.xy));
    let nearestReciprocalDepth = textureLoad(depthTexture, pixel, 0);
    let nearestLinearDepth =
        linearize_reversed_z_depth(nearestReciprocalDepth, view.nearPlane);
    let fragmentLinearDepth =
        linearize_reversed_z_depth(in.position.z, view.nearPlane);

    // Only points within the depth threshold count as the same surface.
    if (fragmentLinearDepth >
        nearestLinearDepth * (1.0 + settings.interpolationDepthThreshold)) {
        discard;
    }

    let weight = kernel_weight(in.quadVertex, settings.interpolationFalloff);

    // Accumulate weight in alpha channel (used afterwards
    // by normalization pass).
    return vec4f(in.color.rgb * weight, weight);
}