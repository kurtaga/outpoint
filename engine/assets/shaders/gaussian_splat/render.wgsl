#include "../common/view.wgsl"

// Must match ProjectedGaussianGpu / the project pass output.
struct ProjectedGaussian {
    mean: vec2f,  // NDC center
    v1: vec2f,    // major semi-axis, pixels (SIGMA-scaled)
    v2: vec2f,    // minor semi-axis, pixels
    color: vec4f, // rgb + opacity
}

@group(0) @binding(0) var<uniform> view: View;
@group(1) @binding(0) var<storage, read> projectedGaussians: array<ProjectedGaussian>;
@group(1) @binding(1) var<storage, read> order: array<u32>;

// Quad spans +-SIGMA standard deviations (matches project.wgsl).
const SIGMA: f32 = 3.0;

const QUAD = array<vec2f, 6>(
    vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(-1.0, 1.0),
    vec2f( 1.0, -1.0), vec2f(1.0,  1.0), vec2f(-1.0, 1.0),
);

struct VertexOutput {
    @builtin(position) clipPosition: vec4f,
    @location(0) @interpolate(flat) color: vec4f,
    @location(1) offset: vec2f, // position within the splat, in sigma units
}

@vertex
fn vertex(
    @builtin(vertex_index) vertexIndex: u32,
    @builtin(instance_index) instanceIndex: u32,
) -> VertexOutput {
    let gaussian = projectedGaussians[order[instanceIndex]];
    let corner = QUAD[vertexIndex];

    // v1/v2 are SIGMA-scaled pixel semi-axes; convert the pixel offset to NDC.
    let pixelOffset = corner.x * gaussian.v1 + corner.y * gaussian.v2;
    let ndcOffset = pixelOffset *
        vec2f(2.0 / f32(view.width), 2.0 / f32(view.height));

    var out: VertexOutput;
    out.clipPosition = vec4f(gaussian.mean + ndcOffset, 0.0, 1.0);
    out.color = gaussian.color;
    out.offset = corner * SIGMA;
    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    let alpha = in.color.a * exp(-0.5 * dot(in.offset, in.offset));
    if (alpha < 1.0 / 255.0) {
        discard;
    }
    // Premultiplied alpha; blended with (One, OneMinusSrcAlpha).
    return vec4f(in.color.rgb * alpha, alpha);
}
