#include "engine://shaders/gaussian_splat/splat.wgsl"

@group(0) @binding(0) var<storage, read> splats: array<Splat>;
@group(0) @binding(1) var<storage, read> order: array<u32>;

override SPLAT_CUTOFF: f32 = 3.0;
override SPLAT_FALLOFF: f32 = 0.5 * SPLAT_CUTOFF * SPLAT_CUTOFF;

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) uv: vec2f, // quad-local corner, [-1, 1]
    @location(1) color: vec4f,
}

// Renormalized 2D gaussian: 1 at the center, exactly 0 at the cutoff edge
// (|uv| = 1), so the quad boundary leaves no seam. Mirrors PlayCanvas's normExp.
fn norm_exp(a: f32) -> f32 {
    let edge = exp(-SPLAT_FALLOFF);
    return (exp(-SPLAT_FALLOFF * a) - edge) / (1.0 - edge);
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32,
    @builtin(instance_index) instanceIndex: u32) -> VertexOutput {
    const QUAD = array<vec2f, 6>(
        vec2f(-1.0, -1.0),
        vec2f( 1.0, -1.0),
        vec2f(-1.0,  1.0),
        vec2f( 1.0, -1.0),
        vec2f( 1.0,  1.0),
        vec2f(-1.0,  1.0),
    );

    let corner = QUAD[vertexIndex % 6u];
    let splat = splats[order[instanceIndex]];

    let mean = unpack2x16float(splat.packedMean);
    let v1 = unpack2x16float(splat.packedV1);
    let v2 = unpack2x16float(splat.packedV2);
    let color = unpack4x8unorm(splat.packedColor);

    // The axes already carry the SPLAT_CUTOFF extent (baked in project.wgsl), so
    // the [-1, 1] corner reaches exactly the cutoff at the quad edge.
    let ndc = mean + corner.x * v1 + corner.y * v2;

    var out: VertexOutput;
    out.position = vec4f(ndc, splat.depth, 1.0);
    out.uv = corner;
    out.color = color;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    // Discard outside the unit circle inscribed in the quad (past the cutoff).
    let a = dot(in.uv, in.uv);
    if (a > 1.0)
    {
        discard;
    }

    let alpha = in.color.a * norm_exp(a);

    // Premultiplied output; the pass blends back-to-front (sorted order) with
    // src = One, dst = OneMinusSrcAlpha.
    return vec4f(in.color.rgb * alpha, alpha);
}
