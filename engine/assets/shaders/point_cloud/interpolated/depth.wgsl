#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/settings.wgsl"
#include "engine://shaders/common/render_frame.wgsl"

@group(0) @binding(0) var<uniform> frame: RenderFrame;
@group(0) @binding(1) var<uniform> view: View;
@group(0) @binding(2) var<uniform> settings: PointCloudSettings;
@group(1) @binding(0) var<storage, read> object: Object;

struct VertexInput {
    @builtin(vertex_index) vertexIndex: u32,
    @location(0) position: vec3f,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) quadVertex: vec2f,
}

@vertex
fn vertex(in: VertexInput) -> VertexOutput {
    var out: VertexOutput;
    out.position = kernel_vertex_position(view, object, in.position,
        quad_vertex(in.vertexIndex), settings.kernelSize,
        settings.kernelDistanceSizeGrowth);
    out.quadVertex = quad_vertex(in.vertexIndex);

    return out;
}

@fragment
fn fragment(in: VertexOutput) {
    // TODO: double check this.
    // An empty fragment shader keeps early-Z.
    // This is important as if KERNEL_SQUARE is defined
    // below function preprocesses to empty.
    kernel_discard(in.quadVertex);
}