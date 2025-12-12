#include "volume.wgsl"
#include "../light/directional_light.wgsl"
#include "phase.wgsl"

struct MarchResult
{
    L: vec3f, // accumulated radiance
    T: vec3f, // transmittance left per channel
};

fn sample_directional_light(light: DirectionalLight, volume: Volume, point: vec3f, number_of_steps: u32) -> vec3f
{
    let ray_to_light = make_ray(point, -light.direction);

    let interval = intersect_volume(ray_to_light, volume);
    if (!interval.valid)
    {
        return light.color * light.intensity;
    }

    var tau: vec3f = vec3f(0.0); // optical depth
    var t: f32 = interval.start;

    let step_size: f32 = (interval.end - interval.start) / f32(number_of_steps);
    for (var i = 0u; i < number_of_steps; i = i + 1u)
    {
        let dt: f32 = min(step_size, interval.end - t);
        let point: vec3f = ray_point(ray_to_light, t + 0.5 * dt);

        let r = length(point - volume.sphere.center);
        if (r < RE)
        {
            // Light ray hit the planet → no sunlight reaches this point
            return vec3f(0.0);
        }


        for (var s = 0u; s < volume.substance_count; s = s + 1u)
        {
            let substance = volume.substances[s];
            let rho: f32 = density(substance, point);

            tau += rho * (substance.sigma_a + substance.sigma_s) * dt;
        }

        t += dt;
    }

    // Beer–Lambert attenuation
    let T_light = exp(-tau); // exp() works on vec3f

    return light.color * light.intensity * T_light;
}

fn march(volume: Volume, ray: Ray, t_start: f32, t_end: f32, number_of_steps: u32) -> MarchResult
{
    var t: f32 = t_start;

    var T: vec3f = vec3f(1.0); // transmittance from camera to current point for each channel
    var L: vec3f = vec3f(0.0); // accumulated radiance

    let lights = array<DirectionalLight, 1>(
        make_directional_light(vec3f(0.0, -1.0, 0.0), vec3f(1.0, 1.0, 1.0), 20.0),
       // make_directional_light(vec3f(1.0, 1.0, 0.0), vec3f(0.8, 0.9, 1.0), 50.0),
        // make_directional_light(vec3f(-1.0, 0.5, -0.5), vec3f(1.0, 0.8, 0.8), 30.0)
    );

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
        for (var s = 0u; s < volume.substance_count; s = s + 1u)
        {
            let substance = volume.substances[s];

            let rho: f32 = density(substance, point);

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
       
        // Loop through lights
        for (var l = 0u; l < 1u; l = l + 1u)
        {
            let light = lights[l];
            let Li: vec3f = sample_directional_light(light, volume, point, number_of_steps);

            let wo = -ray.direction;
            let wi = -light.direction;
            let cos_theta = dot(wo, wi);

            // Loop through substances
            for (var s = 0u; s < volume.substance_count; s = s + 1u)
            {
                let substance = volume.substances[s];
                let rho: f32 = density(substance, point);

                let sigma_s_i: vec3f = rho * substance.sigma_s;

                // Albedo_i(x) = σ_s_i(x) / σ_t(x)
                let albedo: vec3f = vec3f(
                    select(0.0, sigma_s_i.x / sigma_t.x,
                           sigma_t.x > 0.0),
                    select(0.0, sigma_s_i.y / sigma_t.y,
                           sigma_t.y > 0.0),
                    select(0.0, sigma_s_i.z / sigma_t.z,
                           sigma_t.z > 0.0)
                );

                let phase_val: f32 =
                    phase(substance.phase_params, cos_theta);

                L += Li * lost * albedo * phase_val;
            }
        }

        T *= dT; // apply outscattering and absorption
        t += dt;
    }

    return MarchResult(L, T);
}
