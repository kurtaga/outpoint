#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/render_settings.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(1) @binding(0) var<storage, read> object: Object;
@group(2) @binding(0) var<uniform> renderSettings: PointCloudRenderSettings;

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
    out.position = kernel_vertex_position(view, object, in.position,
        quadVertex, renderSettings.kernelSize,
        renderSettings.kernelDistanceSizeGrowth);
    out.color = unpack_rgba(in.color);
    out.quadVertex = quadVertex;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    kernel_clip(in.quadVertex);

    return in.color;
}