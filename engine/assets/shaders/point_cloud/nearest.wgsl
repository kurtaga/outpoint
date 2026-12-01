#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/settings.wgsl"

@group(0) @binding(1) var<uniform> view: View;
@group(0) @binding(2) var<uniform> settings: PointCloudSettings;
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
#if defined KERNEL_PARABOLOID
    @location(2) centerView: vec3f,
    @location(3) radius: f32,
#endif
}

struct FragmentOutput {
    @location(0) color: vec4f,
#if defined KERNEL_PARABOLOID
    @builtin(frag_depth) depth: f32,
#endif
}

@vertex
fn vertex(in: VertexInput) -> VertexOutput {
    let quadVertex = quad_vertex(in.vertexIndex);

    var out: VertexOutput;
    let kernel = kernel_vertex(view, object, in.position,
        quadVertex, settings.kernelSize,
        settings.kernelDistanceSizeGrowth);
    out.position = kernel.clipPosition;
#if defined KERNEL_PARABOLOID
    out.centerView = kernel.centerView;
    out.radius = kernel.radius;
#endif
    out.color = unpack4x8unorm(in.packedColor);
    out.quadVertex = quadVertex;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> FragmentOutput {
    kernel_discard(in.quadVertex);

    var out: FragmentOutput;
    out.color = in.color;
#if defined KERNEL_PARABOLOID
    out.depth = kernel_paraboloid_depth(view, in.centerView, in.radius,
        in.quadVertex);
#endif
    return out;
}