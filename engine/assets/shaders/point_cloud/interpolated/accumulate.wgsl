#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/render_settings.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(1) @binding(0) var<storage, read> object: Object;
@group(2) @binding(0) var depthTexture: texture_depth_2d;
@group(2) @binding(1) var<uniform> renderSettings: PointCloudRenderSettings;

struct VertexInput {
    @location(0) position: vec3f,
    @location(1) color: u32,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
    @location(1) quadVertex: vec2f,
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32, in: VertexInput)
    -> VertexOutput {
    let quadVertex = quad_vertex(vertexIndex);

    var out: VertexOutput;
    out.position = kernel_vertex_position(view, object, in.position, quadVertex,
        renderSettings.kernelSize, renderSettings.kernelDistanceSizeGrowth);
    out.color = unpack_rgba(in.color);
    out.quadVertex = quadVertex;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    kernel_clip(in.quadVertex);

    // Nearest surface at this pixel, from the depth pre-pass.
    let pixel = vec2i(floor(in.position.xy));
    let nearestReciprocalDepth = textureLoad(depthTexture, pixel, 0);
    let nearestLinearDepth =
        linearize_reversed_z_depth(nearestReciprocalDepth, view.nearPlane);
    let fragmentLinearDepth =
        linearize_reversed_z_depth(in.position.z, view.nearPlane);

    // Only points within the depth threshold count as the same surface.
    if (fragmentLinearDepth >
        nearestLinearDepth * (1.0 + renderSettings.depthThreshold)) {
        discard;
    }

    let weight = kernel_weight(in.quadVertex, renderSettings.falloff);

    return vec4f(in.color.rgb * weight, weight);
}