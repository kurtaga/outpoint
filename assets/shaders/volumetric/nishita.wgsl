#include "../light/directional_light.wgsl"
#include "volume.wgsl"

const RE = 6360; // Earth radius (meters)
const RA = 6420; // Atmosphere radius (meters)

const HR : f32 = 7.994f; // Rayleigh scale height (meters)
const HM : f32 = 1.200f; // Mie scale height (meters)

fn make_earth(center: vec3f) -> Sphere
{
    return Sphere(center, RE);
}

fn make_atmosphere(center: vec3f) -> Volume
{
    return Volume(
        0u, // sphere geometry
        Sphere(center, RA),
        2u,
        array<Substance, 3>(
            Substance(
                1u,
                DensityParams(HR),
                vec3f(0.0),
                vec3f(5.8e-3, 13.5e-3, 33.1e-3),
                PhaseParams(1u, 0.0)
            ),
            Substance(
                1u, // density_type = HEIGHT
                DensityParams(HM),
                vec3f(4e-3),
                vec3f(21e-3),
                PhaseParams(2u, 0.98)
            ),
            Substance(
                0u,
                DensityParams(0),
                vec3f(0.0),
                vec3f(0.0),
                PhaseParams(0u, 0.0)
            )
        )
    );
}

fn make_sun() -> DirectionalLight
{
    return DirectionalLight(normalize(vec3f(0.0, -1.0, 0.0)), vec3f(1.0, 1.0, 1.0), 10.0);
}

fn intersect_atmosphere(ray: Ray, atmosphere: Volume, earth: Sphere) -> Interval
{
    let atmosphere_interval: Interval = intersect_volume(ray, atmosphere);

    let earth_interval: Interval = intersect_sphere(ray, earth);

    var t_start = atmosphere_interval.start;
    var t_end = atmosphere_interval.end;

    if (atmosphere_interval.valid)
    {
        if (earth_interval.valid)
        {
            let start = atmosphere_interval.start;
            let end = earth_interval.start;

            return Interval(true, start, end);
        }
    }

    return atmosphere_interval;
}

fn calculate_height(earth: Sphere, point: vec3f) -> f32
{
    let distance = length(point - earth.center);
    return distance - earth.radius;
}

fn sample_sun(sun: DirectionalLight, atmosphere: Volume, earth: Sphere, ray: Ray, t_start: f32, t_end: f32, deleted: u32) -> vec3f
{
    var tau: vec3f = vec3f(0.0); // optical depth
    var t: f32 = t_start;

    let step_size = 20.0f;
    let number_of_steps = u32(ceil((t_end - t_start) / step_size));
    // let step_size: f32 = (t_end - t_start) / f32(number_of_steps);
    for (var i = 0u; i < number_of_steps; i = i + 1u)
    {
        let dt: f32 = min(step_size, t_end - t);
        let point: vec3f = ray_point(ray, t + 0.5 * dt);

        for (var s = 0u; s < atmosphere.substance_count; s = s + 1u)
        {
            let substance = atmosphere.substances[s];

            let height = calculate_height(earth, point);

            let rho: f32 = density(substance, height);

            tau += rho * (substance.sigma_a + substance.sigma_s) * dt;
        }

        t += dt;
    }

    // Beer–Lambert attenuation
    let T = exp(-tau); // exp() works on vec3f

    return sun.color * sun.intensity * T;
}

struct MarchResult
{
    L: vec3f, // accumulated radiance
    T: vec3f, // transmittance left per channel
};

fn march_atmosphere(atmosphere: Volume, earth: Sphere, sun: DirectionalLight, ray: Ray, t_start: f32, t_end: f32, number_of_steps: u32) -> MarchResult
{
    var t: f32 = t_start;

    var T: vec3f = vec3f(1.0); // transmittance from camera to current point for each channel
    var L: vec3f = vec3f(0.0); // accumulated radiance

    let step_size: f32 = (t_end - t_start) / f32(number_of_steps);

    for (var i = 0u; i < number_of_steps; i = i + 1u)
    {
        let dt: f32 = min(step_size, t_end - t);

        let point: vec3f = ray_point(ray, t + 0.5 * dt);

        // Total extinction coefficient (per channel)
        // Unit is 1 / length (e.g. 1/meter) 
        // Answers the question: what is the probability that a photon will be removed from current direction?
        // If particle from different substances can kill or deflect the photon, the probabilities add up
        var sigma_t: vec3f = vec3f(0.0);
        for (var s = 0u; s < atmosphere.substance_count; s = s + 1u)
        {
            let substance = atmosphere.substances[s];

            let height = calculate_height(earth, point);

            let rho: f32 = density(substance, height);

            sigma_t = sigma_t + rho * (substance.sigma_a + substance.sigma_s);
        }

        // If vacuum, skip
        if (max(sigma_t.x, max(sigma_t.y, sigma_t.z)) <= 0.0)
        {
            t += dt;
            continue;
        }

        let dT: vec3f = exp(-sigma_t * dt); // Beer's law
        let lost: vec3f = T * (1.0 - dT); // amount of light scattered or absorbed at this point
       
        let sun_ray: Ray = Ray(point, -sun.direction);

        let sun_ray_earth_interval: Interval = intersect_sphere(sun_ray, earth);

        if (sun_ray_earth_interval.valid)
        {
            // Earth blocks sun ray
            t += dt;
            continue;
        }

        let sun_ray_atmosphere_interval: Interval = intersect_atmosphere(sun_ray, atmosphere, earth);

        if (!sun_ray_atmosphere_interval.valid)
        {
            // Earth blocks sun ray
            t += dt;
            continue;
        }

        let Li: vec3f = sample_sun(sun, atmosphere, earth, sun_ray, sun_ray_atmosphere_interval.start,
        sun_ray_atmosphere_interval.end, number_of_steps);

        let wo = -ray.direction;
        let wi = sun_ray.direction;
        let cos_theta = dot(wo, wi);

        // Loop through substances
        for (var s = 0u; s < atmosphere.substance_count; s = s + 1u)
        {
            let substance = atmosphere.substances[s];
            let height = calculate_height(earth, point);

            let rho: f32 = density(substance, height);

            let sigma_s_i: vec3f = rho * substance.sigma_s;

            // Albedo_i(x) = σ_s_i(x) / σ_t(x)
            // Attention to division by zero
            let albedo: vec3f = vec3f(
                select(0.0, sigma_s_i.x / sigma_t.x, sigma_t.x > 0.0),
                select(0.0, sigma_s_i.y / sigma_t.y, sigma_t.y > 0.0),
                select(0.0, sigma_s_i.z / sigma_t.z, sigma_t.z > 0.0)
            );

            let phase_val: f32 = phase(substance.phase_params, cos_theta);

            L += Li * lost * albedo * phase_val;
        }
        

        T *= dT; // apply outscattering and absorption
        t += dt;
    }

    return MarchResult(L, T);
}