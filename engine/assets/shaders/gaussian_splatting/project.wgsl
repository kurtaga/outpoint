#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/utils.wgsl"
#include "engine://shaders/gaussian_splatting/splat.wgsl"
#if defined HAS_SPHERICAL_HARMONICS
#include "engine://shaders/gaussian_splatting/spherical_harmonics.wgsl"
#endif

struct GaussianSplattingParameters {
    splatScale: f32,
}

struct Gaussian {
    position: vec3f,
    packedColor: u32, // opacity in alpha channel
    scale: vec3f,
    _pad0: f32,
    rotation: vec4f, // quaternion (x, y, z, w), matching glm's default layout
}

// Tunable.
override WORKGROUP_SIZE_X: u32;
override SPLAT_CUTOFF_SIGMAS: f32;
override SPLAT_MAX_SIGMA_PIXELS: f32;
override SPLAT_DILATION: f32;

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> parameters: GaussianSplattingParameters;
@group(0) @binding(2) var<storage, read_write> splats: array<Splat>;
@group(0) @binding(3) var<storage, read_write> splatCount: atomic<u32>;
@group(0) @binding(4) var<storage, read_write> viewDepthKeys: array<u32>;
@group(1) @binding(0) var<storage> object: Object;
@group(2) @binding(0) var<storage, read> gaussians: array<Gaussian>;
#if defined HAS_SPHERICAL_HARMONICS
@group(2) @binding(1) var<storage, read>
packedSphericalHarmonicsCoefficients: array<vec2u>;
#endif

fn rotation_matrix(quaternion: vec4f) -> mat3x3f {
    let x: f32 = quaternion.x;
    let y: f32 = quaternion.y;
    let z: f32 = quaternion.z;
    let w: f32 = quaternion.w;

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

fn scale_matrix(scale: vec3f) -> mat3x3f {
    return mat3x3f(
        scale.x, 0, 0,
        0, scale.y, 0,
        0, 0, scale.z,
    );
}

fn projection_jacobian_matrix(viewPosition: vec3f,
    focalLengthPixels: vec2f) -> mat3x3f {
    let x: f32 = viewPosition.x;
    let y: f32 = viewPosition.y;
    let z: f32 = viewPosition.z;
    let fx: f32 = focalLengthPixels.x;
    let fy: f32 = focalLengthPixels.y;

    return mat3x3f(
        fx / -z, 0.0, 0.0,
        0.0, fy / -z, 0.0,
        fx * x / (z * z), fy * y / (z * z), 0.0,
    );
}

@compute @workgroup_size(WORKGROUP_SIZE_X, 1, 1)
fn project(@builtin(global_invocation_id) globalInvocationId: vec3u) {
    let gaussianIndex: u32 = globalInvocationId.x;
    if (gaussianIndex >= arrayLength(&gaussians))
    {
        return;
    }

    let gaussian: Gaussian = gaussians[gaussianIndex];

    let eyeRelativePosition: vec3f =
        (object.localToWorldLinear * vec4f(gaussian.position, 1.0)).xyz +
        high_low_vec3_subtract(object.translation, view.translation);
    let viewPosition: vec3f =
        (view.worldToViewLinear * vec4f(eyeRelativePosition, 1.0)).xyz;

    let viewDepth: f32 = -viewPosition.z;

    // Near plane cull.
    if (viewDepth < view.nearPlane)
    {
        return;
    }

    let worldToViewLinear: mat3x3f = to_mat3x3(view.worldToViewLinear);
    let localToWorldLinear: mat3x3f = to_mat3x3(object.localToWorldLinear);

    let V: mat3x3f = worldToViewLinear * localToWorldLinear;
    let R: mat3x3f = rotation_matrix(normalize(gaussian.rotation));
    let S: mat3x3f = scale_matrix(gaussian.scale * parameters.splatScale);
    let J: mat3x3f =
        projection_jacobian_matrix(viewPosition, view.focalLengthPixels);

    let T: mat3x3f = J * V * R * S;
    let C: mat3x3f = T * transpose(T); // covariance matrix

    // "a" is X variance, d is Y variance, b is the covariance.
    // Dilation adds a fixed variance, enlarging tiny splats so they cover
    // at least a pixel and don't flicker (taken from EWA low-pass filter).
    // 3DGS sets 0.3 empirically and its optimized Gaussian clouds need this.
    // TODO: Gaussian clouds from other optimizers may need a different value.
    let a: f32 = C[0][0] + SPLAT_DILATION;
    let b: f32 = C[0][1];
    let d: f32 = C[1][1] + SPLAT_DILATION;

    let meanVariance: f32 = (a + d) / 2.0;
    let halfVarianceDifference: f32 = length(vec2f((a - d) / 2.0, b));
    // Eigenvalues of C.
    // Lambda is variance.
    let lambda1: f32 = meanVariance + halfVarianceDifference; // major
    let lambda2: f32 = max(meanVariance - halfVarianceDifference, 0.1); // minor

    let maxSigmaPixels: f32 = min(SPLAT_MAX_SIGMA_PIXELS,
        min(f32(view.width), f32(view.height)));
    // Sigma is standard deviation.
    let sigma1: f32 = min(sqrt(lambda1), maxSigmaPixels);
    let sigma2: f32 = min(sqrt(lambda2), maxSigmaPixels);

    // Closed-form eigenvector of a 2x2 matrix, taken from:
    // https://people.math.harvard.edu/~knill/teaching/math21b2004/exhibits/2dmatrices/index.html
    var eigenvector1: vec2f;
    if (abs(b) > 1e-6 * meanVariance)
    {
        eigenvector1 = normalize(vec2f(b, lambda1 - a));
    }
    else if (a >= d)
    {
        eigenvector1 = vec2f(1.0, 0.0);
    }
    else
    {
        eigenvector1 = vec2f(0.0, 1.0);
    }
    // Eigenvectors of a symmetric matrix are perpendicular.
    let eigenvector2: vec2f = vec2f(eigenvector1.y, -eigenvector1.x);

    let ndcPerPixel: vec2f =
        vec2f(2.0 / f32(view.width), 2.0 / f32(view.height));

    let axis1: vec2f =
        eigenvector1 * SPLAT_CUTOFF_SIGMAS * sigma1 * ndcPerPixel;
    let axis2: vec2f =
        eigenvector2 * SPLAT_CUTOFF_SIGMAS * sigma2 * ndcPerPixel;

    let clipPosition: vec4f = view.viewToClip * vec4f(viewPosition, 1.0);
    let ndcPosition: vec3f = clipPosition.xyz / clipPosition.w;
    let mean: vec2f = ndcPosition.xy;

    // Off-screen cull, taken from:
    // https://github.com/playcanvas/engine/blob/02f355152a79ec95c50d1f9e6c80790df963746d/src/scene/shader-lib/wgsl/chunks/gsplat/compute-gsplat-common.js#L242-L264
    let radius: vec2f = sqrt(axis1 * axis1 + axis2 * axis2);
    if (any(abs(mean) - radius > vec2f(1.0)))
    {
        return;
    }

    let baseColor: vec4f = unpack4x8unorm(gaussian.packedColor);
    var rgb: vec3f = baseColor.rgb;
#if defined HAS_SPHERICAL_HARMONICS
    // "eyeRelativePosition" is already relative to camera in world space.
    // We transpose localToWorldLinear to get worldToLocalLinear.
    let worldToLocalLinear: mat3x3f = transpose(localToWorldLinear);
    let direction: vec3f = normalize(worldToLocalLinear * eyeRelativePosition);
    rgb = apply_spherical_harmonics(gaussianIndex, direction, rgb);
#endif
    let color: vec4f = vec4f(rgb, baseColor.a);

    // Only survivor splats reach here.
    let splatIndex: u32 = atomicAdd(&splatCount, 1u);
    splats[splatIndex] = Splat(
        pack2x16float(mean),
        pack2x16float(axis1),
        pack2x16float(axis2),
        pack4x8unorm(color),
        ndcPosition.z
    );

    // NOTE: flip the bits, so that ascending sort results in
    // far to near ordering.
    viewDepthKeys[splatIndex] = ~bitcast<u32>(viewDepth);
}