// Constants and evaluation taken from:
// https://github.com/graphdeco-inria/diff-gaussian-rasterization/blob/main/cuda_rasterizer/auxiliary.h.

const SH_C0: f32 = 0.28209479177387814;
const SH_C1: f32 = 0.4886025119029199;
const SH_C2 = array<f32, 5>(
	1.0925484305920792,
	-1.0925484305920792,
	0.31539156525252005,
	-1.0925484305920792,
	0.5462742152960396,
);
const SH_C3 = array<f32, 7>(
	-0.5900435899266435,
	2.890611442640554,
	-0.4570457994644658,
	0.3731763325901154,
	-0.4570457994644658,
	1.445305721320277,
	-0.5900435899266435,
);

fn cumulative_directional_coefficient_count(degree: u32) -> u32 {
	if (degree >= 3u) {
		return 15u;
	}
	if (degree == 2u) {
		return 8u;
	}
	if (degree == 1u) {
		return 3u;
	}
	return 0u;
}

// Each splat holds all coefficients of the stored degree, even when fewer
// are evaluated.
fn load_coefficient(splatIndex: u32, coefficient: u32) -> vec3f {
	let stride = 2u * cumulative_directional_coefficient_count(
		SPHERICAL_HARMONICS_STORED_DEGREE);
	let offset = splatIndex * stride + coefficient * 2u;

	let rg = unpack2x16float(sphericalHarmonics[offset]);
	let b = unpack2x16float(sphericalHarmonics[offset + 1u]).x;

	return vec3f(rg, b);
}

// Non-directional 0-degree is already evaluated
// into the GaussianGpu "color" field.
fn evaluate_directional_spherical_harmonics(splatIndex: u32,
    direction: vec3f) -> vec3f {
	let x = direction.x;
	let y = direction.y;
	let z = direction.z;

	var result = vec3f(0);

    if (SPHERICAL_HARMONICS_DEGREE >= 1u)
    {
        result = -SH_C1 * y * load_coefficient(splatIndex, 0u)
            + SH_C1 * z * load_coefficient(splatIndex, 1u)
            - SH_C1 * x * load_coefficient(splatIndex, 2u);

        if (SPHERICAL_HARMONICS_DEGREE >= 2u) {
            let xx = x * x;
            let yy = y * y;
            let zz = z * z;
            let xy = x * y;
            let yz = y * z;
            let xz = x * z;

            result += SH_C2[0] * xy * load_coefficient(splatIndex, 3u)
                + SH_C2[1] * yz * load_coefficient(splatIndex, 4u)
                + SH_C2[2] * (2.0 * zz - xx - yy) *
                    load_coefficient(splatIndex, 5u)
                + SH_C2[3] * xz * load_coefficient(splatIndex, 6u)
                + SH_C2[4] * (xx - yy) * load_coefficient(splatIndex, 7u);

            if (SPHERICAL_HARMONICS_DEGREE >= 3u) {
                result += SH_C3[0] * y * (3.0 * xx - yy)
                        * load_coefficient(splatIndex, 8u)
                    + SH_C3[1] * xy * z *
                        load_coefficient(splatIndex, 9u)
                    + SH_C3[2] * y * (4.0 * zz - xx - yy)
                        * load_coefficient(splatIndex, 10u)
                    + SH_C3[3] * z * (2.0 * zz - 3.0 * xx - 3.0 * yy)
                        * load_coefficient(splatIndex, 11u)
                    + SH_C3[4] * x * (4.0 * zz - xx - yy)
                        * load_coefficient(splatIndex, 12u)
                    + SH_C3[5] * z * (xx - yy) *
                        load_coefficient(splatIndex, 13u)
                    + SH_C3[6] * x * (xx - 3.0 * yy)
                        * load_coefficient(splatIndex, 14u);
            }
        }
    }

	return result;
}

// "direction" is a unit vector pointing
// from the camera to the Gaussian in local space.
fn apply_directional_spherical_harmonics(splatIndex: u32, direction: vec3f,
    color: vec3f) -> vec3f {
	return max(color + evaluate_directional_spherical_harmonics(splatIndex,
		direction), vec3f(0.0));
}