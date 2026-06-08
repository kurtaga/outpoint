struct PointLight
{
    position: vec3<f32>,
    color: vec3<f32>,
    intensity: f32,
    radius: f32,
};

fn make_point_light(position: vec3<f32>, color: vec3<f32>, intensity: f32, radius: f32) -> PointLight
{
    return PointLight(position, color, intensity, radius);
}