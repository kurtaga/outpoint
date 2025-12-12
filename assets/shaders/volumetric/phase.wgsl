#include "../constants.wgsl"

struct PhaseParams
{
    phase_type: u32, // 0 = isotropic, 1 = rayleigh, 2 = henvey-greenstein, 3 = schlick
    g: f32,
};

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
    let denom = 1.0 + g2 - 2.0 * g * cosTheta;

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