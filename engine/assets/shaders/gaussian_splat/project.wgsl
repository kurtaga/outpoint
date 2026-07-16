#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/indirect_args.wgsl"
#include "engine://shaders/common/utils.wgsl"

struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f, // quaternion (w, x, y, z)
    shDc: u32,
    opacity: f32
}

struct Splat {
    mean: vec2f,
    v1: vec2f,
    v2: vec2f,
    color: vec4f
}

struct GaussianSplatSettings {
    sigma: f32,
    dilation: f32,
}

override workgroup_size_x: u32;

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> settings: GaussianSplatSettings;
@group(1) @binding(0) var<storage> object: Object;
@group(2) @binding(0) var<storage, read> gaussians: array<Gaussian>;
@group(3) @binding(0) var<storage, read_write> splats: array<Splat>;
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
    let z = viewPosition.z;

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

    // TODO: this predates the camera-relative View. worldToViewRotation is
    // rotation-only, so positions must first be rebased against
    // view.positionHigh/Low for this transform to be correct.
    let localToViewMatrix = view.worldToViewRotation * object.localToWorldMatrix;
    let viewPosition = (localToViewMatrix * vec4f(gaussian.position, 1.0)).xyz;

    let depth = -viewPosition.z;

    // Cull first: culled splats must not consume a draw slot. (No far plane;
    // the projection is reversed-Z infinite-far.)
    if (depth < view.nearPlane)
    {
        return;
    }

    let V = mat3x3f(localToViewMatrix[0].xyz, localToViewMatrix[1].xyz,
        localToViewMatrix[2].xyz);
    let R = quaternion_to_mat3x3f(normalize(gaussian.rotation));
    let S = scale_to_mat3x3f(gaussian.scale);
    let J = jacobian_mat3x3f(viewPosition, view.focalLengthPixels);

    let T = J * V * R * S;
    let C = T * transpose(T);

    // Low-pass dilation, convolve with the pixel reconstruction filter (EWA
    // antialiasing) so sub-pixel splats don't vanish/flicker.
    let a = C[0][0] + settings.dilation;
    let b = C[0][1];
    let d = C[1][1] + settings.dilation;

    let mid = (a + d) / 2.0;
    let radius = length(vec2f((a - d) / 2.0, b));
    let lambda1 = mid + radius;
    let lambda2 = max(mid - radius, 0.1);

    // The covariance is in pixels (the Jacobian carries focalLengthPixels), so
    // the axes are pixel-space; scale to NDC here so the draw shader can add
    // them straight onto the NDC mean. 1 px = 2 / viewport in NDC.
    let toNdc = vec2f(2.0 / f32(view.width), 2.0 / f32(view.height));
    let v1 = normalize(vec2f(b, lambda1 - a))
        * settings.sigma * sqrt(lambda1) * toNdc;
    let v2 = normalize(vec2f(a - lambda1, b))
        * settings.sigma * sqrt(lambda2) * toNdc;

    let clipPosition = view.viewToClip * vec4f(viewPosition, 1.0);
    let mean = clipPosition.xy / clipPosition.w;

    let color = vec4f(unpack_rgba(gaussian.shDc).rgb, gaussian.opacity);

    // Only survivors reach here, so the atomic compacts to a dense draw range.
    let slot = atomicAdd(&drawArgs.instanceCount, 1u);
    order[slot] = slot;
    splats[slot] = Splat(mean, v1, v2, color);
    depthKeys[slot] = ~bitcast<u32>(depth);
}