// Fullscreen-triangle blit: samples a source texture and writes it to the
// bound color target. Draw with 3 vertices and no vertex buffer.
#include "engine://shaders/common/fullscreen.wgsl"

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) uv: vec2f,
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32) -> VertexOutput {
    let position: vec4f = fullscreen_vertex_position(vertexIndex);

    var out: VertexOutput;
    out.position = position;
    // Clip space [-1, 1] -> texture UV [0, 1], flipping Y (clip is Y-up,
    // texture space is Y-down).
    out.uv = position.xy * vec2f(0.5, -0.5) + vec2f(0.5, 0.5);
    return out;
}

@group(0) @binding(0) var source: texture_2d<f32>;
@group(0) @binding(1) var sourceSampler: sampler;

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    return textureSample(source, sourceSampler, in.uv);
}
