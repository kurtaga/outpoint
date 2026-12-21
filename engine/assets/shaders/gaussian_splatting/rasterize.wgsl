#include "engine://shaders/common/quad.wgsl"
#include "engine://shaders/gaussian_splatting/splat.wgsl"

@group(0) @binding(0) var<storage, read> splats: array<Splat>;
@group(0) @binding(1) var<storage, read> order: array<u32>;

// Tunable.
override SPLAT_CUTOFF_SIGMAS: f32;

// Derived (calculated).
override SPLAT_FALLOFF: f32 = 0.5 * SPLAT_CUTOFF_SIGMAS * SPLAT_CUTOFF_SIGMAS;

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) quadPosition: vec2f,
    @location(1) color: vec4f,
}

// Renormalized 2D gaussian (1 at the mean, exactly 0 at the splat cutoff).
// Taken from:
// https://github.com/playcanvas/engine/pull/8030
fn norm_exp(radiusSquared: f32) -> f32 {
    let edge: f32 = exp(-SPLAT_FALLOFF);
    return (exp(-SPLAT_FALLOFF * radiusSquared) - edge) / (1.0 - edge);
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32) -> VertexOutput {
    let slot: u32 = vertexIndex / QUAD_VERTEX_COUNT;
    let corner: vec2f = QUAD_VERTICES[vertexIndex % QUAD_VERTEX_COUNT];
    let splat: Splat = splats[order[slot]];

    let mean: vec2f = unpack2x16float(splat.packedMean);
    let axis1: vec2f = unpack2x16float(splat.packedAxis1);
    let axis2: vec2f = unpack2x16float(splat.packedAxis2);
    let color: vec4f = unpack4x8unorm(splat.packedColor);

    let ndc: vec2f = mean + corner.x * axis1 + corner.y * axis2;

    var out: VertexOutput;
    out.position = vec4f(ndc, splat.ndcDepth, 1.0);
    out.quadPosition = corner;
    out.color = color;

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    // Discard fragments outside the unit circle inscribed
    // in the quad (past the splat cutoff).
    let radiusSquared: f32 = dot(in.quadPosition, in.quadPosition);
    if (radiusSquared > 1.0)
    {
        discard;
    }

    // Discard invisible fragments, so they do not write to the depth buffer.
    let alpha: f32 = in.color.a * norm_exp(radiusSquared);
    if (alpha < 1.0 / 255.0)
    {
        discard;
    }

    // TODO: think about doing front-to-back (probably faster
    // due to early exit)?
    // Premultiplied output, the pass blends back-to-front with
    // src = One and dst = OneMinusSrcAlpha.
    return vec4f(in.color.rgb * alpha, alpha);
}
