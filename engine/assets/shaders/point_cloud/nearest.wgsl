#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/settings.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> settings: PointCloudSettings;
@group(1) @binding(0) var<storage, read> object: Object;

struct VisibleObject {
    transitionState: u32, // 0 = None, 1 = In, 2 = Out
    transitionPercentage: f32,
}
@group(1) @binding(2) var<storage, read> visibleObject: VisibleObject;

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

// 4x4 Bayer ordered-dither threshold in (0, 1) for the given screen pixel.
fn dither_threshold(pixel: vec2u) -> f32 {
    var matrix = array<f32, 16>(
        0.0, 8.0, 2.0, 10.0,
        12.0, 4.0, 14.0, 6.0,
        3.0, 11.0, 1.0, 9.0,
        15.0, 7.0, 13.0, 5.0
    );
    let index = (pixel.y % 4u) * 4u + (pixel.x % 4u);
    return (matrix[index] + 0.5) / 16.0;
}

// How present the object should be, 0 (gone) to 1 (fully shown). Fade-in ramps
// up, fade-out ramps down; steady objects are fully present.
fn transition_presence() -> f32 {
    if (visibleObject.transitionState == 1u) { // In
        return visibleObject.transitionPercentage;
    }
    if (visibleObject.transitionState == 2u) { // Out
        return 1.0 - visibleObject.transitionPercentage;
    }
    return 1.0;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    kernel_discard(in.quadVertex);

    // Dithered (screen-door) LOD fade: rather than blending, discard fragments
    // against an ordered-dither pattern so the tile dissolves in/out. No blend,
    // no sort, and discarded pixels don't write depth.
    let presence = transition_presence();
    if (presence < dither_threshold(vec2u(in.position.xy))) {
        discard;
    }

    return in.color;
}