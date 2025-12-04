#include "volume.wgsl"
#include "../light/directional_light.wgsl"

struct MarchResult
{
    L: vec3f, // accumulated radiance
    T: f32, // transmittance left
};

fn sample_directional_light(light: DirectionalLight, volume: Volume, point: vec3f) -> vec3f
{
    let point_to_light_dir = -light.direction;

    let to_light_ray = make_ray(point, point_to_light_dir);

    let interval = intersect_volume(to_light_ray, volume);
    if (!interval.valid)
    {
        return light.color * light.intensity;
    }

    let distance = interval.end - interval.start;
    let sigma_t = volume.sigma_a + volume.sigma_s;

    let T = exp(-sigma_t * distance);

    let Li = light.color  * light.intensity * T;

    return Li;
}

fn march(volume: Volume, ray: Ray, t_start: f32, t_end: f32, step_size: f32) -> MarchResult
{
    // Total extinction coefficient
    let sigma_t = volume.sigma_a + volume.sigma_s;

    // Avoid divide-by-zero if medium is vacuum
    if (sigma_t <= 0.0)
    {
        return MarchResult(vec3f(0.0, 0.0, 0.0), 1.0);
    }

    let albedo = volume.sigma_s / sigma_t;   // fraction of extinction that is scattering

    var t = t_start;

    var T = 1.0; // transmittance from camera to current point
    var L = vec3f(0.0); // accumulated radiance
    
    let lights = array<DirectionalLight, 1>(
        make_directional_light(vec3f(0.0, 0.0, -1.0), vec3f(1.0, 1.0, 1.0), 100.0),
       // make_directional_light(vec3f(1.0, 1.0, 0.0), vec3f(0.8, 0.9, 1.0), 50.0),
        // make_directional_light(vec3f(-1.0, 0.5, -0.5), vec3f(1.0, 0.8, 0.8), 30.0)
    );

    while (t < t_end)
    {
        if (T <= 1e-3)
        {
            // TODO: russian roulette termination
            break;
        }

        let dt = min(step_size, t_end - t);

        let t_mid = t + 0.5 * dt;
        let point = ray_point(ray, t_mid);

        // TODO: heterogenous for now
        let sigma_t_at_point = density_at(volume, point) * sigma_t;

        let dT = exp(-sigma_t_at_point * dt); // transmittance over this step
        let lost = T * (1.0 - dT); // amount of light scattered or absorbed at this point
        let inscattered = albedo * lost; // amount of light scattered at this point

        for (var i = 0u; i < 1u; i = i + 1u)
        {
            let Li = sample_directional_light(lights[i], volume, point);

            // TODO: for now isotropic phase function
            let phase = 1.0 / (4.0 * PI);

            L += Li * inscattered * phase;
        }

        T *= dT; // apply outscattering and absorption

        t += dt;
    }

    return MarchResult(L, T);
}
