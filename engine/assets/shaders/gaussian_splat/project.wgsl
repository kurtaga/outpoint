#include "../common/view.wgsl"
#include "../common/object.wgsl"
#include "../common/draw_indirect_args.wgsl"
#include "../common/utils.wgsl"

// 3d.
struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f, // quaternion (w, x, y, z)
    shDc: u32,
    opacity: f32
}

// 2d.
struct ProjectedGaussian {
    mean: vec2f,
    v1: vec2f,
    v2: vec2f,
    color: vec4f
}

// Quad spans +-SIGMA standard deviations; the gaussian tail beyond ~3 is
// negligible (exp(-4.5) ~ 1%).
const SIGMA: f32 = 3.0;

// Workgroup size, supplied by the host at pipeline creation (single source of
// truth lives in C++).
override workgroup_size_x: u32;

@group(0) @binding(0) var<uniform> view: View;

@group(1) @binding(0) var<storage> object: Object;

@group(2) @binding(0) var<storage, read> gaussians: array<Gaussian>;

@group(3) @binding(0) var<storage, read_write> projectedGaussians :
    array<ProjectedGaussian>;
@group(3) @binding(1) var<storage, read_write> depthKeys: array<u32>;
@group(3) @binding(2) var<storage, read_write> drawArgs : DrawIndirectArgs;
@group(3) @binding(3) var<storage, read_write> order: array<u32>;

fn quaternion_to_mat3x3f(q: vec4f) -> mat3x3f {
    let x = q.y;
    let y = q.z;
    let z = q.w;
    let w = q.x;

    return mat3x3f(
        1 - 2 * (y * y + z * z),
        2 * (x * y + w * z),
        2 * (x * z - w * y),

        2 * (x * y - w * z),
        1 - 2 * (x * x + z * z),
        2 * (y * z + w * x),

        2 * (x * z + w * y),
        2 * (y * z - w * x),
        1 - 2 * (x * x + y * y),
    );
}

fn scale_to_mat3x3f(s: vec3f) -> mat3x3f {
    return mat3x3f(
        s.x, 0, 0,
        0, s.y, 0,
        0, 0, s.z,
    );
}

fn jacobian_mat3x3f(viewPosition: vec3f, focalLength: vec2f) -> mat3x3f {
    let x = viewPosition.x;
    let y = viewPosition.y;
    let z = viewPosition.z; // negative: RH view space looks down -z
    return mat3x3f(
      focalLength.x / -z, 0.0, 0.0,
      0.0, focalLength.y / -z, 0.0,
      focalLength.x * x / (z * z), focalLength.y * y / (z * z), 0.0,
    );
}

@compute @workgroup_size(workgroup_size_x, 1, 1)
fn compute(@builtin(global_invocation_id) id : vec3u) {
    let index = id.x;
    if (index >= arrayLength(&gaussians))
    {
        return;
    }

    let gaussian = gaussians[index];
    let localToViewMatrix = view.viewMatrix * object.localToWorldMatrix;
    let viewPosition = (localToViewMatrix * vec4f(gaussian.position, 1.0)).xyz;

    // Prepend negative sign, as view.near/far are positive values
    // and viewPosition.z is negative.
    let depth = -viewPosition.z;

    // Every splat claims a slot, so the sort runs over a full, gap-free array
    // and slots stay unique across multiple clouds.
    let slot = atomicAdd(&drawArgs.instanceCount, 1u);
    order[slot] = slot;

    // Cull by parking off-frustum splats at the back of the sort with a
    // zero-area footprint, so they draw nothing.
    if (depth < view.nearPlane || depth > view.farPlane)
    {
        projectedGaussians[slot] =
            ProjectedGaussian(vec2f(0.0), vec2f(0.0), vec2f(0.0), vec4f(0.0));
        depthKeys[slot] = 0xffffffffu;
        return;
    }

    let V = mat3x3f(localToViewMatrix[0].xyz, localToViewMatrix[1].xyz,
        localToViewMatrix[2].xyz);
    let R = quaternion_to_mat3x3f(normalize(gaussian.rotation));
    let S = scale_to_mat3x3f(gaussian.scale);
    let J = jacobian_mat3x3f(viewPosition, view.focalLength);

    let T = J * V * R * S;
    let C = T * transpose(T);

    // Low-pass dilation: convolve with the pixel reconstruction filter (EWA
    // antialiasing) so sub-pixel splats don't vanish/flicker.
    let a = C[0][0] + 0.3;
    let b = C[0][1];
    let d = C[1][1] + 0.3;

    // Eigenvalues of the symmetric 2x2: midpoint +- spread.
    let mid = (a + d) / 2.0;
    let radius = length(vec2f((a - d) / 2.0, b));
    let lambda1 = mid + radius;
    // Floor keeps a minimum footprint and guards sqrt against fp roundoff.
    let lambda2 = max(mid - radius, 0.1);

    // v2 is perpendicular to v1, hence (a - lambda1, b), not lambda2.
    let v1 = normalize(vec2f(b, lambda1 - a)) * SIGMA * sqrt(lambda1);
    let v2 = normalize(vec2f(a - lambda1, b)) * SIGMA * sqrt(lambda2);

    let clipPosition = view.projectionMatrix * vec4f(viewPosition, 1.0);
    let mean = clipPosition.xy / clipPosition.w;

    let color = vec4f(unpack_rgba(gaussian.shDc).rgb, gaussian.opacity);

    projectedGaussians[slot] = ProjectedGaussian(mean, v1, v2, color);

    // Ascending sort is back-to-front: invert so far splats get the smallest
    // key and land before the culled sentinels.
    depthKeys[slot] = ~bitcast<u32>(depth);
}