#include "engine://shaders/gaussian_splat/splat.wgsl"

@group(0) @binding(0) var<storage, read> splats: array<Splat>;
@group(0) @binding(1) var<storage, read> order: array<u32>;

override SPLAT_CUTOFF: f32 = 3.0;
override SPLAT_FALLOFF: f32 = 0.5 * SPLAT_CUTOFF * SPLAT_CUTOFF;

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) uv: vec2f,
    @location(1) color: vec4f,
    @location(2) @interpolate(flat) seed: u32
}

// FIXME: literal copy of render.wgsl norm_exp, this has to be addressed.
fn norm_exp(a: f32) -> f32 {
    let edge = exp(-SPLAT_FALLOFF);
    return (exp(-SPLAT_FALLOFF * a) - edge) / (1.0 - edge);
}

// lowbias32 by Chris Wellons (https://nullprogram.com/blog/2018/07/31/),
// same as SuperSplat's pickHash.
fn lowbias32(value: u32) -> u32 {
    var x = value;
    x ^= x >> 16u;
    x *= 0x7feb352du;
    x ^= x >> 15u;
    x *= 0x846ca68bu;
    x ^= x >> 16u;
    return x;
}

// FIXME: literal copy of render.wgsl vertex shader, this has to be addressed.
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
    // Identifies the splat for the rolls. Not instanceIndex: the slot changes
    // every frame, so the rolls (and picks) would flicker.
    out.seed = splat.packedMean ^ bitcast<u32>(splat.depth);

    return out;
}

// No return type specified as there is no color targets, only depth.
// Each splat survives at a pixel with probability equal to its alpha there;
// the depth test then keeps the nearest survivor.
@fragment
fn fragment(in: VertexOutput) {
    // Discard outside the unit circle inscribed in the quad (past the cutoff).
    let a = dot(in.uv, in.uv);
    if (a > 1.0)
    {
        discard;
    }

    let alpha = in.color.a * norm_exp(a);

    // Random per pixel and per splat, so splats covering one pixel roll
    // independently.
    let pixel = vec2u(in.position.xy); // convert to unsigned
    let hash = lowbias32(pixel.x ^ lowbias32(pixel.y ^ lowbias32(in.seed)));
    // Top 24 bits, exactly representable in f32, mapped to [0, 1).
    let roll = f32(hash >> 8u) / 16777216.0;

    if (roll >= alpha)
    {
        discard;
    }
}
