#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/settings.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> settings: PointCloudSettings;
@group(1) @binding(0) var<storage, read> object: Object;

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
    let quadVertex = quad_vertex(in.vertexIndex);

    var out: VertexOutput;
    out.position = kernel_vertex_position(view, object, in.position,
        quadVertex, settings.kernelSize,
        settings.kernelDistanceSizeGrowth);
    out.color = unpack4x8unorm(in.packedColor);
    out.quadVertex = quadVertex;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    kernel_discard(in.quadVertex);

    return in.color;
}