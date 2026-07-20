fn relative_translation(translationHigh: vec3f, translationLow: vec3f,
    viewTranslationHigh: vec3f, viewTranslationLow: vec3f) -> vec3f
{
    let highDifference = translationHigh - viewTranslationHigh;
    let lowDifference = translationLow - viewTranslationLow;

    return highDifference + lowDifference;
}

// Depth value is proportional to the reciprocal
// of the world-space depth 1/z, rather than linear.
// This requires converting back to linear when reasoning about geometry.
fn linearize_reversed_z_depth(reciprocalDepth: f32, nearPlane: f32) -> f32 {
	return nearPlane / reciprocalDepth;
}
