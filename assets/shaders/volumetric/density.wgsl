
#include "substance.wgsl"

fn density_constant() -> f32
{
    return 1.0;
}

fn density_height(h: f32, H: f32) -> f32
{
    return exp(-h / H);
}

fn density(substance: Substance, h: f32) -> f32
{
    if (substance.density_type == 0u)
    {
        // Homogeneous (fog, clouds)
        return density_constant();
    }
    else if (substance.density_type == 1u)
    {
        return density_height(h, substance.density_params.H);
    }

    return 0.0;
}