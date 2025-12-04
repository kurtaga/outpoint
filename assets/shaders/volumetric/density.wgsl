
#include "volume.wgsl"

fn density_at(volume: Volume, point: vec3f) -> f32
{
    let signed_distance = point - volume.sphere.center;
    let distance = length(signed_distance);

    if (distance > volume.sphere.radius)
    {
        return 0.0;
    }

    let t = distance / volume.sphere.radius;  // 0 at center, 1 at edge
    let density = 1.0 - t;  // linear falloff
    return max(density, 0.0);
}
