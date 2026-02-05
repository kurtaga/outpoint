#include "../common/constants.wgsl"
#include "substance.wgsl"

fn phase_isotropic() -> f32
{
    return 1.0 / (4.0 * PI);
}

fn phase_rayleigh(cosTheta: f32) -> f32
{
    return 3.0 / (16.0 * PI) * (1.0 + cosTheta * cosTheta);
}

// Mie scattering is often approximated using the Henyey-Greenstein phase function
// with g around 0.8 for aerosols and cloud droplets.
fn phase_henyey_greenstein(cosTheta: f32, g: f32) -> f32
{
    let g2 = g * g;
    // This "+" in between lost you 2 hours of debugging - it was "-" before.
    // There are two conventions.
    // If wi and wo both point away from the scattering point (PBRT convention),
    // then the correct form is:
    // denom = 1 + g^2 + 2 g cosTheta
    // If wi points toward the point (traditional physics convention), use:
    // denom = 1 + g^2 - 2 g cosTheta
    let denom = 1.0 + g2 + 2.0 * g * cosTheta;

    return (1.0 - g2) / (4.0 * PI * pow(denom, 1.5));
}

// Fast approximation to Henyey-Greenstein phase function
fn phase_schlick(cosTheta: f32, g: f32) -> f32
{
    let k = 1.55 * g - 0.55 * g * g * g;
    let denom = 1.0 - k * cosTheta;

    return (1.0 - k * k) / (4.0 * PI * denom * denom);
}

fn phase(params: PhaseParams, cosTheta: f32) -> f32
{
    if (params.phase_type == 0u)
    {
        return phase_isotropic();
    }
    else if (params.phase_type == 1u)
    {
        return phase_rayleigh(cosTheta);
    }
    else if (params.phase_type == 2u)
    {
        return phase_henyey_greenstein(cosTheta, params.g);
    }
    else if (params.phase_type == 3u)
    {
        return phase_schlick(cosTheta, params.g);
    }
    else
    {
        // Not supported phase function
        return 0.0;
    }
}