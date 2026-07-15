// TODO: rename to unpack_rgba8?
fn unpack_rgba(packedColor: u32) -> vec4f
{
    let r = f32((packedColor) & 0xFFu) / 255.0;
    let g = f32((packedColor >> 8) & 0xFFu) / 255.0;
    let b = f32((packedColor >> 16) & 0xFFu) / 255.0;
    let a = f32((packedColor >> 24) & 0xFFu) / 255.0;

    return vec4f(r, g, b, a);
}

fn relative_translation(positionHigh: vec3f, positionLow: vec3f,
    viewPositionHigh: vec3f, viewPositionLow: vec3f) -> vec3f
{
    let highDifference = positionHigh - viewPositionHigh;
    let lowDifference = positionLow - viewPositionLow;

    return highDifference + lowDifference;
}

// Depth value is proportional to the reciprocal
// of the world-space depth 1/z, rather than linear.
// This requires converting back to linear when reasoning about geometry.
fn linearize_reversed_z_depth(reciprocalDepth: f32, nearPlane: f32) -> f32 {
	return nearPlane / reciprocalDepth;
}
