// Fullscreen-triangle blit: samples a source texture and writes it to the
// bound color target. Draw with 3 vertices and no vertex buffer.

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) uv: vec2f,
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32) -> VertexOutput {
    // One oversized triangle covering clip space [-1, 1]; the off-screen
    // portion is clipped away, so it acts as a fullscreen quad.
    const CORNERS = array<vec2f, 3>(
        vec2f(-1.0, -1.0),
        vec2f( 3.0, -1.0),
        vec2f(-1.0,  3.0),
    );

    let corner = CORNERS[vertexIndex];

    var out: VertexOutput;
    out.position = vec4f(corner, 0.0, 1.0);
    // Clip space [-1, 1] -> texture UV [0, 1], flipping Y (clip is Y-up,
    // texture space is Y-down).
    out.uv = corner * vec2f(0.5, -0.5) + vec2f(0.5, 0.5);
    return out;
}

@group(0) @binding(0) var source: texture_2d<f32>;
@group(0) @binding(1) var sourceSampler: sampler;

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    return textureSample(source, sourceSampler, in.uv);
}
