
#include "volume.wgsl"

fn density_constant() -> f32
{
    return 1.0;
}



fn density_height(h: f32, H: f32) -> f32
{
    return exp(-h / H);
}

fn density(substance: Substance, point: vec3f) -> f32
{
    let r = length(point);              // distance from planet center
    let h = r - RE;           // height above ground

    // Outside atmosphere or underground
    if (h < 0.0 || r > RA)
    {
        return 0.0;
    }

    if (substance.density_type == 0u)
    {
        // Homogeneous (fog, clouds)
        return 1.0;
    }
    else if (substance.density_type == 1u)
    {
        // Rayleigh (air molecules)
        return density_height(h, HR);
    }
    else if (substance.density_type == 2u)
    {
        // Mie (aerosols)
        return density_height(h, HM);
    }

    return 0.0;
}

// Heterogeneous density for a sphere, center is more dense
// fn density_sphere(volume: Volume, point: vec3f) -> f32
// {
//     let signed_distance = point - volume.sphere.center;
//     let distance = length(signed_distance);

//     if (distance > volume.sphere.radius)
//     {
//         return 0.0;
//     }

//     let t = distance / volume.sphere.radius;  // 0 at center, 1 at edge
//     let density = 1.0 - t;  // linear falloff
//     return max(density, 0.0);
// }

