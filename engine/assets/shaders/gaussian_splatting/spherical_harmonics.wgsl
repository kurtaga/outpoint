// Constants and evaluation taken from:
// https://github.com/graphdeco-inria/diff-gaussian-rasterization/blob/main/cuda_rasterizer/auxiliary.h.

const SH_C1: f32 = 0.4886025119029199;
const SH_C2: array<f32, 5> = array(
	1.0925484305920792,
	-1.0925484305920792,
	0.31539156525252005,
	-1.0925484305920792,
	0.5462742152960396,
);
const SH_C3: array<f32, 7> = array(
	-0.5900435899266435,
	2.890611442640554,
	-0.4570457994644658,
	0.3731763325901154,
	-0.4570457994644658,
	1.445305721320277,
	-0.5900435899266435,
);

// Tunable.
override SPHERICAL_HARMONICS_EVALUATED_DEGREE: u32;
override SPHERICAL_HARMONICS_STORED_DEGREE: u32;

// Derived (calculated).
override SPHERICAL_HARMONICS_COEFFICIENTS_PER_GAUSSIAN: u32 =
	(SPHERICAL_HARMONICS_STORED_DEGREE + 1u) *
	(SPHERICAL_HARMONICS_STORED_DEGREE + 1u) - 1u;

fn load_coefficient(gaussianIndex: u32, coefficientIndex: u32) -> vec3f {
    // Each Gaussian holds all coefficients of the stored degree,
    // even when fewer are evaluated.
    let packed: vec2u = packedSphericalHarmonicsCoefficients[gaussianIndex *
        SPHERICAL_HARMONICS_COEFFICIENTS_PER_GAUSSIAN + coefficientIndex];

	let rg: vec2f = unpack2x16float(packed.x);
	let b: f32 = unpack2x16float(packed.y).x;

	return vec3f(rg, b);
}

// Non-directional degree 0 is already evaluated
// into the GaussianGpu "color" field.
fn evaluate_spherical_harmonics(gaussianIndex: u32,
    direction: vec3f) -> vec3f {
	let x: f32 = direction.x;
	let y: f32 = direction.y;
	let z: f32 = direction.z;

	var result: vec3f = vec3f(0);

    if (SPHERICAL_HARMONICS_EVALUATED_DEGREE >= 1u)
    {
        result = -SH_C1 * y * load_coefficient(gaussianIndex, 0u)
            + SH_C1 * z * load_coefficient(gaussianIndex, 1u)
            - SH_C1 * x * load_coefficient(gaussianIndex, 2u);

        if (SPHERICAL_HARMONICS_EVALUATED_DEGREE >= 2u) {
            let xx: f32 = x * x;
            let yy: f32 = y * y;
            let zz: f32 = z * z;
            let xy: f32 = x * y;
            let yz: f32 = y * z;
            let xz: f32 = x * z;

            result += SH_C2[0] * xy * load_coefficient(gaussianIndex, 3u)
                + SH_C2[1] * yz * load_coefficient(gaussianIndex, 4u)
                + SH_C2[2] * (2.0 * zz - xx - yy) *
                    load_coefficient(gaussianIndex, 5u)
                + SH_C2[3] * xz * load_coefficient(gaussianIndex, 6u)
                + SH_C2[4] * (xx - yy) * load_coefficient(gaussianIndex, 7u);

            if (SPHERICAL_HARMONICS_EVALUATED_DEGREE >= 3u) {
                result += SH_C3[0] * y * (3.0 * xx - yy)
                        * load_coefficient(gaussianIndex, 8u)
                    + SH_C3[1] * xy * z *
                        load_coefficient(gaussianIndex, 9u)
                    + SH_C3[2] * y * (4.0 * zz - xx - yy)
                        * load_coefficient(gaussianIndex, 10u)
                    + SH_C3[3] * z * (2.0 * zz - 3.0 * xx - 3.0 * yy)
                        * load_coefficient(gaussianIndex, 11u)
                    + SH_C3[4] * x * (4.0 * zz - xx - yy)
                        * load_coefficient(gaussianIndex, 12u)
                    + SH_C3[5] * z * (xx - yy) *
                        load_coefficient(gaussianIndex, 13u)
                    + SH_C3[6] * x * (xx - 3.0 * yy)
                        * load_coefficient(gaussianIndex, 14u);
            }
        }
    }

	return result;
}

// "direction" is a unit vector pointing
// from the camera to the Gaussian in local space.
fn apply_spherical_harmonics(gaussianIndex: u32, direction: vec3f,
    color: vec3f) -> vec3f {
	return max(color + evaluate_spherical_harmonics(gaussianIndex,
		direction), vec3f(0.0));
}