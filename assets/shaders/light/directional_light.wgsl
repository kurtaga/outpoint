struct DirectionalLight
{
    // Dir points from light source to the scene
    direction: vec3f, // normalized
    color: vec3f,
    intensity: f32,
}

fn make_directional_light(direction: vec3f, color: vec3f, intensity: f32) -> DirectionalLight
{
    return DirectionalLight(normalize(direction), color, intensity);
}