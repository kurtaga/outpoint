#include "engine://shaders/point_cloud/kernel.wgsl"
#include "engine://shaders/point_cloud/settings.wgsl"
#include "engine://shaders/common/render_frame.wgsl"

@group(0) @binding(0) var<uniform> frame: RenderFrame;
@group(0) @binding(1) var<uniform> view: View;
@group(0) @binding(2) var<uniform> settings: PointCloudSettings;
@group(1) @binding(0) var<storage, read> object: Object;

// Reveal: the visible radius grows from 0 to REVEAL_MAX_RADIUS over
// REVEAL_DURATION_SEC seconds, then holds.
override REVEAL_DURATION_SEC: f32 = 6.0;
override REVEAL_MAX_RADIUS: f32 = 3000.0;
// Seconds a point spends fading from REVEAL_EDGE_COLOR to its own colour
// once the wavefront has passed it.
override REVEAL_SETTLE_SEC: f32 = 1.0;
const REVEAL_EDGE_COLOR = vec3f(17.0 / 255.0, 17.0 / 255.0, 19.0 / 255.0);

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
    let centerPosition =
        (object.localToWorldLinear * vec4f(in.position, 1.0)).xyz +
        high_low_vec3_subtract(object.translation, view.translation);


    let distanceToEye = length(centerPosition);

    // The wavefront reaches a given distance at a known time, so a point can
    // derive how long it has been visible from its distance alone.
    let revealTime =
        (distanceToEye / REVEAL_MAX_RADIUS) * REVEAL_DURATION_SEC;
    let age = frame.wrappedElapsedSec - revealTime;
//
//    if (age < 0.0 || distanceToEye > REVEAL_MAX_RADIUS)
//    {
//        out.position = vec4f(0.0, 0.0, 2.0, 1.0); // z > w: clipped away
//        return out;
//    }
//
//    // Grey at the wavefront, own colour once settled.
//    let settle = min(age / REVEAL_SETTLE_SEC, 1.0);
//    out.color = vec4f(mix(REVEAL_EDGE_COLOR, out.color.rgb, settle),
//        out.color.a);

    out.quadVertex = quadVertex;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    kernel_discard(in.quadVertex);

    return in.color;
}