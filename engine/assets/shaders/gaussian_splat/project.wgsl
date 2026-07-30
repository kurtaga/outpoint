#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/indirect_args.wgsl"
#include "engine://shaders/common/utils.wgsl"
#include "engine://shaders/gaussian_splat/splat.wgsl"

struct GaussianSplatSettings {
    // Global multiplier on each gaussian's scale; 1.0 = original size.
    splatScale: f32,
}

struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f, // quaternion (x, y, z, w), matching glm's default layout
    shDc: u32,
    opacity: f32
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

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> settings: GaussianSplatSettings;
@group(1) @binding(0) var<storage> object: Object;
@group(2) @binding(0) var<storage, read> gaussians: array<Gaussian>;
@group(3) @binding(0) var<storage, read_write> splats: array<Splat>;
@group(3) @binding(1) var<storage, read_write> depthKeys: array<u32>;
@group(3) @binding(2) var<storage, read_write> drawArgs : DrawIndirectArgs;

// Per-tile base slot, bound with a dynamic offset (one entry per visible tile).
// Lives in group 3 (not its own group) to stay within the maxBindGroups=4 limit.
struct SplatBase {
    base: u32,
}
@group(3) @binding(3) var<storage, read> splatBase: SplatBase;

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

    // Deterministic global slot for this splat: the tile's base plus the local
    // index. Unlike an atomicAdd counter this is identical every frame, so the
    // radix sort always sees the same data distribution and produces a stable
    // order. (The old atomic slot was non-deterministic and flickered on some
    // WebGPU backends, e.g. Chrome's Dawn.)
    let slot = splatBase.base + index;

    let gaussian = gaussians[index];

    // Rebase the gaussian center into camera-relative world space (world axes,
    // origin at the camera) so the rotation-only worldToViewLinear can carry
    // it into view space. Mirrors the point cloud kernel.
    let worldPosition =
        (object.localToWorldLinear * vec4f(gaussian.position, 1.0)).xyz +
        relative_translation(object.translationHigh, object.translationLow,
            view.translationHigh, view.translationLow);
    let viewPosition =
        (view.worldToViewLinear * vec4f(worldPosition, 1.0)).xyz;

    let depth = -viewPosition.z;

    // Cull: culled splats keep their deterministic slot but get a sentinel max
    // key so they sort to the very back, past the survivor draw count. We must
    // still write the key (never a bare early return), or the slot would keep a
    // stale key from a previous frame. Near plane only (reversed-Z, infinite far).
    if (depth < view.nearPlane)
    {
        // Degenerate (zero-size, zero-alpha) splat so a culled slot renders
        // nothing even if it ever lands inside the drawn range; sentinel key
        // sorts it to the back. Never leave splats[slot] stale here.
        splats[slot] = Splat(0u, 0u, 0u, 0u);
        depthKeys[slot] = 0xFFFFFFFFu;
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
        splats[slot] = Splat(0u, 0u, 0u, 0u); // degenerate: renders nothing
        depthKeys[slot] = 0xFFFFFFFFu;         // sentinel: sorts to the back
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
    let S = scale_to_mat3x3f(gaussian.scale * settings.splatScale);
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

    let v1 = normalize(vec2f(b, lambda1 - a))
        * SPLAT_CUTOFF * sigma1 * toNdc;
    let v2 = normalize(vec2f(a - lambda1, b))
        * SPLAT_CUTOFF * sigma2 * toNdc;

    let mean = clipPosition.xy / clipPosition.w;

    let rgba = vec4f(unpack4x8unorm(gaussian.shDc).rgb, gaussian.opacity);

    // Only survivors reach here. The atomic is now just a survivor counter for
    // the indirect draw (not the slot); the slot is the deterministic one above.
    _ = atomicAdd(&drawArgs.instanceCount, 1u);
    splats[slot] = Splat(
        pack2x16float(mean),
        pack2x16float(v1),
        pack2x16float(v2),
        pack4x8unorm(rgba),
    );

    depthKeys[slot] = ~bitcast<u32>(depth);
}