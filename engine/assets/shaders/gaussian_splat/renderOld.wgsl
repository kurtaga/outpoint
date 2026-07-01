#include "../common/view.wgsl"
#include "../common/object.wgsl"

// Must match engine::Gaussian (vec3 fields align to 16, so the struct is 64B).
struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f, // quaternion (w, x, y, z)
    sh_dc: u32,      // packed RGBA8 base color
    opacity: f32,
}

@group(0) @binding(0) var<uniform> view: ViewGpu;
@group(1) @binding(0) var<storage, read> gaussians: array<Gaussian>;
@group(1) @binding(1) var<storage, read> order: array<u32>; // depth-sorted indices
@group(2) @binding(0) var<storage, read> objects: array<ObjectGpu>;

struct VertexOutput {
    @builtin(position) clipPosition: vec4f,
    @location(0) @interpolate(flat) color: vec4f, // rgb + opacity
    @location(1) conic: vec2f,                     // position within the splat, in sigma units
}

fn unpack_color(c: u32) -> vec3f {
    return vec3f(
        f32((c       ) & 0xFFu),
        f32((c >>  8u) & 0xFFu),
        f32((c >> 16u) & 0xFFu),
    ) / 255.0;
}

// quaternion (w, x, y, z) -> 3x3 rotation (column-major)
fn quat_to_mat3(q: vec4f) -> mat3x3f {
    let w = q.x; let x = q.y; let y = q.z; let z = q.w;
    let xx = x * x; let yy = y * y; let zz = z * z;
    let xy = x * y; let xz = x * z; let yz = y * z;
    let wx = w * x; let wy = w * y; let wz = w * z;
    return mat3x3f(
        1.0 - 2.0 * (yy + zz), 2.0 * (xy + wz),       2.0 * (xz - wy),
        2.0 * (xy - wz),       1.0 - 2.0 * (xx + zz), 2.0 * (yz + wx),
        2.0 * (xz + wy),       2.0 * (yz - wx),       1.0 - 2.0 * (xx + yy),
    );
}

const QUAD = array<vec2f, 6>(
    vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(-1.0, 1.0),
    vec2f( 1.0, -1.0), vec2f(1.0,  1.0), vec2f(-1.0, 1.0),
);

// The quad spans +-SIGMA standard deviations of the gaussian.
const SIGMA: f32 = 3.0;

@vertex
fn vs_main(
    @builtin(vertex_index) vi: u32,
    @builtin(instance_index) ii: u32,
) -> VertexOutput {
    let g = gaussians[order[ii]];
    let model = objects[g.objectIndex].localToWorldMatrix;

    // World-space 3D covariance: Sigma = (Rm Rg S)(Rm Rg S)^T.
    let rm = mat3x3f(model[0].xyz, model[1].xyz, model[2].xyz);
    let rg = quat_to_mat3(normalize(g.rotation));
    let s = mat3x3f(
        g.scale.x, 0.0, 0.0,
        0.0, g.scale.y, 0.0,
        0.0, 0.0, g.scale.z,
    );
    let mtx = rm * rg * s;
    let sigmaWorld = mtx * transpose(mtx);

    // To view space.
    let w = mat3x3f(view.viewMatrix[0].xyz, view.viewMatrix[1].xyz, view.viewMatrix[2].xyz);
    let sigmaView = w * sigmaWorld * transpose(w);

    let viewPos = (view.viewMatrix * model * vec4f(g.position, 1.0)).xyz;

    // Focal lengths in pixels (ViewGpu.focal isn't populated, so derive them).
    let fx = view.projectionMatrix[0][0] * f32(view.width) * 0.5;
    let fy = view.projectionMatrix[1][1] * f32(view.height) * 0.5;

    // Jacobian of perspective projection at viewPos (rows of the 2x3 matrix).
    let z = viewPos.z; // negative
    let jr0 = vec3f(fx / -z, 0.0, fx * viewPos.x / (z * z));
    let jr1 = vec3f(0.0, fy / -z, fy * viewPos.y / (z * z));

    // 2D screen-space covariance = J Sigma J^T, plus a low-pass dilation.
    let t0 = sigmaView * jr0;
    let t1 = sigmaView * jr1;
    let cov00 = dot(jr0, t0) + 0.3;
    let cov01 = dot(jr0, t1);
    let cov11 = dot(jr1, t1) + 0.3;

    // Eigen-decomposition of the symmetric 2x2 covariance.
    let mid = 0.5 * (cov00 + cov11);
    let disc = sqrt(max(mid * mid - (cov00 * cov11 - cov01 * cov01), 1e-9));
    let l1 = mid + disc;
    let l2 = max(mid - disc, 0.0);

    var axis1: vec2f;
    if (abs(cov01) < 1e-6) {
        axis1 = select(vec2f(0.0, 1.0), vec2f(1.0, 0.0), cov00 >= cov11);
    } else {
        axis1 = normalize(vec2f(l1 - cov11, cov01));
    }
    let axis2 = vec2f(-axis1.y, axis1.x);

    let corner = QUAD[vi];
    let pixelOffset =
        corner.x * SIGMA * sqrt(l1) * axis1 +
        corner.y * SIGMA * sqrt(l2) * axis2;

    let clipCenter = view.projectionMatrix * vec4f(viewPos, 1.0);
    let ndcOffset = pixelOffset * vec2f(2.0 / f32(view.width), 2.0 / f32(view.height));

    var out: VertexOutput;
    out.clipPosition = vec4f(
        clipCenter.xy + ndcOffset * clipCenter.w,
        clipCenter.z,
        clipCenter.w,
    );
    out.color = vec4f(unpack_color(g.sh_dc), g.opacity);
    out.conic = corner * SIGMA;
    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    let alpha = in.color.a * exp(-0.5 * dot(in.conic, in.conic));
    if (alpha < 1.0 / 255.0) {
        discard;
    }
    // Premultiplied alpha; blended back-to-front with (One, OneMinusSrcAlpha).
    return vec4f(in.color.rgb * alpha, alpha);
}
