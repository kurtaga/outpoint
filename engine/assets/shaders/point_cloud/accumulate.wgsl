#include "engine://shaders/point_cloud/billboard.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(1) @binding(0) var<storage, read> object: Object;

// Nearest-surface depth from the pre-pass, and the interpolation parameters.
@group(2) @binding(0) var depthTexture: texture_depth_2d;
@group(2) @binding(1) var<uniform> interpolation: SurfaceInterpolation;

struct SurfaceInterpolation {
    // Depth band around the nearest surface within which points blend.
    depthThreshold: f32,
}

// Gaussian weight steepness across the splat. At the disc edge (r = 1) the
// weight is exp(-GAUSSIAN_FALLOFF), so ~0.
// TODO: expose as a kernel parameter.
const GAUSSIAN_FALLOFF = 5.0;

struct VertexInput {
    @location(0) position: vec3f,
    @location(1) color: u32,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
    @location(1) offset: vec2f, // quad-local corner in [-1, 1]
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32, in: VertexInput)
    -> VertexOutput {
    let offset = quad_vertex(vertexIndex);

    var out: VertexOutput;
    // TODO: pass billboard size through consts or a uniform.
    out.position = billboard_vertex_position(view, object,
        in.position, offset, 0.05, 0.001);
    out.color = unpack_rgba(in.color);
    out.offset = offset;
    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    // Round splat: discard fragments outside the unit disc.
    let radiusSquared = dot(in.offset, in.offset);
    if (radiusSquared > 1.0) {
        discard;
    }

    // Nearest surface at this pixel, from the depth pre-pass.
    let pixel = vec2i(floor(in.position.xy));
    let nearestReciprocalDepth = textureLoad(depthTexture, pixel, 0);
    let nearestDepth =
        linearize_reversed_z_depth(nearestReciprocalDepth, view.nearPlane);
    let fragmentDepth =
        linearize_reversed_z_depth(in.position.z, view.nearPlane);

    if (fragmentDepth > nearestDepth * (1.0 + interpolation.depthThreshold)) {
        discard;
    }

    // Gaussian falloff: centre contributes more than the rim. The normalize
    // pass divides by the summed weight, so absolute scale is irrelevant.
    let weight = exp(-GAUSSIAN_FALLOFF * radiusSquared);
    return vec4f(in.color.rgb * weight, weight);
}
