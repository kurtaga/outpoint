// Depth value is proportional to the reciprocal
// of the world-space depth 1/z, rather than linear.
// This requires converting back to linear when reasoning about geometry.
fn linearize_reversed_z_depth(reciprocalDepth: f32, nearPlane: f32) -> f32 {
	return nearPlane / reciprocalDepth;
}

// FIXME: (issue #9) handle color spaces properly.
fn linear_to_srgb(color: vec3f) -> vec3f {
	let low: vec3f = color * 12.92;
	let high: vec3f = 1.055 * pow(color, vec3f(1.0 / 2.4)) - 0.055;
	return select(high, low, color <= vec3f(0.0031308));
}

fn to_mat3x3(transform: mat4x4f) -> mat3x3f {
	return mat3x3f(transform[0].xyz, transform[1].xyz, transform[2].xyz);
}