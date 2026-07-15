#include "engine://shaders/point_cloud/billboard.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(1) @binding(0) var<storage, read> object: Object;

struct VertexInput {
    @location(0) position: vec3f,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) offset: vec2f, // quad-local corner in [-1, 1]
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32, in: VertexInput)
    -> VertexOutput {
    let offset = quad_vertex(vertexIndex);

    var out: VertexOutput;
    // TODO: pass billboard size through consts or a uniform.
    out.position = billboard_vertex_position(view, object, in.position, offset,
        0.05, 0.001);
    out.offset = offset;
    return out;
}

// Depth only, round splat: carve the disc so the pre-pass surface matches the
// accumulate pass and no square corner writes a spurious nearer depth.
@fragment
fn fragment(in: VertexOutput) {
    if (dot(in.offset, in.offset) > 1.0) {
        discard;
    }
}
