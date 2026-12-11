#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/indirect_args.wgsl"
#include "engine://shaders/common/utils.wgsl"
#include "engine://shaders/gaussian_splatting/splat.wgsl"
#if defined HAS_SPHERICAL_HARMONICS
#include "engine://shaders/gaussian_splatting/spherical_harmonics.wgsl"
#endif

struct GaussianSplattingParameters {
    // Global multiplier on each gaussian's scale; 1.0 = original size.
    splatScale: f32,
}

struct Gaussian {
    position: vec3f,
    packedColor: u32, // opacity in alpha
    scale: vec3f,
    _pad0: f32,
    rotation: vec4f, // quaternion (x, y, z, w), matching glm's default layout
}

override WORKGROUP_SIZE_X: u32;
override SPLAT_CUTOFF: f32 = 3.0;
override SPLAT_FALLOFF: f32 = 0.5 * SPLAT_CUTOFF * SPLAT_CUTOFF;
// Max projected std-dev in pixels. Caps how large a splat can grow as its
// covariance blows up near z = 0, so close/grazing splats can't smear across
// the screen. Lower = more aggressive clamp.
override MAX_SPLAT_PIXEL_SIZE: f32 = 1024.0;
// EWA low-pass added to the covariance diagonal so sub-pixel splats don't
// vanish/flicker.
override SPLAT_DILATION: f32 = 0.3;
#if defined HAS_SPHERICAL_HARMONICS
// Degree evaluated: the asset's own, clamped by the parameters.
override SPHERICAL_HARMONICS_DEGREE: u32 = 0;
// Degree the buffer is packed with (the asset's own), sets the stride.
override SPHERICAL_HARMONICS_STORED_DEGREE: u32 = 0;
#endif

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> parameters: GaussianSplattingParameters;
@group(1) @binding(0) var<storage> object: Object;
@group(2) @binding(0) var<storage, read> gaussians: array<Gaussian>;
#if defined HAS_SPHERICAL_HARMONICS
@group(2) @binding(1) var<storage, read> sphericalHarmonics: array<u32>;
#endif
@group(3) @binding(0) var<storage, read_write> splats: array<Splat>;
@group(3) @binding(1) var<storage, read_write> depthKeys: array<u32>;
@group(3) @binding(2) var<storage, read_write> drawArgs : DrawIndirectArgs;

fn quaternion_to_mat3x3f(q: vec4f) -> mat3x3f {
    let x = q.x;
    let y = q.y;
    let z = q.z;
    let w = q.w;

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

@compute @workgroup_size(WORKGROUP_SIZE_X, 1, 1)
fn compute(@builtin(global_invocation_id) id : vec3u) {
    let index = id.x;
    if (index >= arrayLength(&gaussians))
    {
        return;
    }

    let gaussian = gaussians[index];

    // Rebase the gaussian center into camera-relative world space (world axes,
    // origin at the camera) so the rotation-only worldToViewLinear can carry
    // it into view space. Mirrors the point cloud kernel.
    let worldPosition =
        (object.localToWorldLinear * vec4f(gaussian.position, 1.0)).xyz +
        high_low_vec3_subtract(object.translation, view.translation);
    let viewPosition =
        (view.worldToViewLinear * vec4f(worldPosition, 1.0)).xyz;

    let depth = -viewPosition.z;

    // Cull first: culled splats consume no draw slot and skip the covariance
    // work below. Near plane only (no far plane; reversed-Z, infinite far).
    if (depth < view.nearPlane)
    {
        return;
    }

    // Off-screen (side-plane) cull: discard splats whose center falls outside
    // the frustum sides, with 20% slack so a large splat straddling the edge
    // still projects. clip.w scales with depth, so the bound widens correctly
    // with distance. Without this, far off-axis splats survive and smear.
    let clipPosition = view.viewToClip * vec4f(viewPosition, 1.0);
    let clipBound = 1.2 * clipPosition.w;
    if (clipPosition.x < -clipBound || clipPosition.x > clipBound ||
        clipPosition.y < -clipBound || clipPosition.y > clipBound)
    {
        return;
    }

    // Linear local->view transform for the covariance (rotation + scale only;
    // translation does not affect covariance). Both matrices are translation-
    // free, so their upper-left 3x3 parts compose the frame.
    let worldToView = mat3x3f(view.worldToViewLinear[0].xyz,
        view.worldToViewLinear[1].xyz, view.worldToViewLinear[2].xyz);
    let localToWorld = mat3x3f(object.localToWorldLinear[0].xyz,
        object.localToWorldLinear[1].xyz,
        object.localToWorldLinear[2].xyz);

    let V = worldToView * localToWorld;
    let R = quaternion_to_mat3x3f(normalize(gaussian.rotation));
    let S = scale_to_mat3x3f(gaussian.scale * parameters.splatScale);
    let J = jacobian_mat3x3f(viewPosition, view.focalLengthPixels);

    let T = J * V * R * S;
    let C = T * transpose(T);

    // Low-pass dilation, convolve with the pixel reconstruction filter (EWA
    // antialiasing) so sub-pixel splats don't vanish/flicker.
    let a = C[0][0] + SPLAT_DILATION;
    let b = C[0][1];
    let d = C[1][1] + SPLAT_DILATION;

    let mid = (a + d) / 2.0;
    let radius = length(vec2f((a - d) / 2.0, b));
    let lambda1 = mid + radius;
    let lambda2 = max(mid - radius, 0.1);

    // The covariance is in pixels (the Jacobian carries focalLengthPixels), so
    // the axes are pixel-space; scale to NDC here so the draw shader can add
    // them straight onto the NDC mean. 1 px = 2 / viewport in NDC.
    let toNdc = vec2f(2.0 / f32(view.width), 2.0 / f32(view.height));

    // Clamp the projected pixel std-dev: MAX_SPLAT_PIXEL_SIZE is the tunable
    // cap, the viewport min is a hard "never exceed the screen" safety.
    let vmin = min(MAX_SPLAT_PIXEL_SIZE,
        min(f32(view.width), f32(view.height)));
    let sigma1 = min(sqrt(lambda1), vmin);
    let sigma2 = min(sqrt(lambda2), vmin);

    // Major axis direction, the eigenvector of lambda1. For round splats
    // (a ~ d, b ~ 0) it is the difference of nearly equal numbers, so any
    // direction will do: fall back to x rather than normalize a zero vector.
    // The minor axis is its perpendicular, not computed separately: on
    // macOS, Chrome compiles shaders with fast math, which may evaluate the
    // two near-cancelling expressions differently, skewing the quad and
    // cutting the gaussian off with a hard edge.
    let major = vec2f(b, lambda1 - a);
    let majorLengthSquared = dot(major, major);
    let majorDirection = select(vec2f(1.0, 0.0),
        major * inverseSqrt(max(majorLengthSquared, 1e-30)),
        majorLengthSquared > 1e-12 * mid * mid);
    let minorDirection = vec2f(majorDirection.y, -majorDirection.x);

    let v1 = majorDirection * SPLAT_CUTOFF * sigma1 * toNdc;
    let v2 = minorDirection * SPLAT_CUTOFF * sigma2 * toNdc;

    let mean = clipPosition.xy / clipPosition.w;
    let clipDepth = clipPosition.z / clipPosition.w;

    let packedColor = unpack4x8unorm(gaussian.packedColor);
    var rgb = packedColor.rgb;
#if defined HAS_SPHERICAL_HARMONICS
    // worldPosition is already relative to camera in world space.
    // We transpose localToWorld to get worldToLocal.
    let worldToLocal = transpose(localToWorld);
    let direction = normalize(worldToLocal * worldPosition);
    rgb = apply_directional_spherical_harmonics(index, direction, rgb);
#endif
    let color = vec4f(rgb, packedColor.a);

    // Only survivors reach here, so the atomic compacts to a dense draw range.
    let slot = atomicAdd(&drawArgs.instanceCount, 1u);
    splats[slot] = Splat(
        pack2x16float(mean),
        pack2x16float(v1),
        pack2x16float(v2),
        pack4x8unorm(color),
        clipDepth
    );
    depthKeys[slot] = ~bitcast<u32>(depth);
}