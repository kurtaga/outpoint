struct DensityParams
{
    H: f32,
}

struct PhaseParams
{
    phase_type: u32, // 0 = isotropic, 1 = rayleigh, 2 = henvey-greenstein, 3 = schlick
    g: f32,
};

// Substance is some medium (aerosols, water drops) in volume with certain absorption and scattering properties
struct Substance
{
    density_type: u32, // 0 = constant, 1 = height, 2 = noise
    density_params: DensityParams,

    sigma_a: vec3f, // absorption coefficient for each channel
    sigma_s: vec3f, // scattering coefficient for each channel

    phase_params: PhaseParams,
}