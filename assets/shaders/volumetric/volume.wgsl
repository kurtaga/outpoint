#include "../constants.wgsl"
#include "ray.wgsl"
#include "phase.wgsl"

struct Plane
{
    normal: vec3<f32>, // normalized
    d: f32, // distance from origin along normal
};

fn make_plane(normal: vec3f, point: vec3f) -> Plane
{
    let n = normalize(normal);
    let d = -dot(n, point);

    return Plane(n, d);
}

struct Sphere
{
    center : vec3<f32>,
    radius : f32,
}

// Substance is some medium (aerosols, water drops) in volume with certain absorption and scattering properties
struct Substance
{
    density_type: u32, // 0 = constant, 1 = height, 2 = noise

    sigma_a: vec3f, // absorption coefficient for each channel
    sigma_s: vec3f, // scattering coefficient for each channel

    phase_params: PhaseParams,
}

struct Volume
{
    geometry_type: u32, // 0 = sphere
    sphere: Sphere,

    substance_count: u32,
    substances: array<Substance, 3>,    
};


fn make_sphere(center: vec3f, radius: f32) -> Volume
{
    return Volume(
        0u,                         // geometry_type
        Sphere(center, radius),     // sphere
        2u,                         // substance_count
        array<Substance, 3>(
            // Substance 0 (Rayleigh)
            Substance(
                1u, // density_type = HEIGHT
                vec3f(0.0), // sigma_a ≈ 0
                vec3f(5.8e-3, 13.5e-3, 33.1e-3), // sigma_s (βR)
                PhaseParams(1u, 0.0)
            ),

            // Substance 1 (Mie)
            Substance(
                2u, // density_type = HEIGHT
                vec3f(4e-3),           // small absorption
                vec3f(21e-3),           // sigma_s (βM)
                PhaseParams(2u, 0.76)
            ),

            // Substance 2 (unused)
            Substance(
                0u,
                vec3f(0.0),
                vec3f(0.0),
                PhaseParams(0u, 0.0)
            )
        )
    );
}

struct Interval
{
    valid : bool, // whether the interval is non-empty (implies intersection occurs)
    start : f32,
    end : f32,
};

fn intersect_plane(ray: Ray, plane: Plane) -> Interval
{
    let denom = dot(plane.normal, ray.direction);

    // Ray parallel to plane
    if (abs(denom) < 1e-6)
    {
        return Interval(false, 0.0, 0.0); // no intersection
    }

    // TODO: understand better, derive yourself
    let t = -(dot(plane.normal, ray.origin) + plane.d) / denom;

    // Behind the ray origin
    if (t < 0.0)
    {
        return Interval(false, 0.0, 0.0);
    }

    return Interval(true, t, t); // Single intersection point
}

// https://www.scratchapixel.com/lessons/3d-basic-rendering/minimal-ray-tracer-rendering-simple-shapes/ray-sphere-intersection.html
fn intersect_sphere(ray: Ray, sphere: Sphere) -> Interval
{
    // L = C - O
    let L = sphere.center - ray.origin;

    // Distance along ray to closest point to center
    let t_ca = dot(L, ray.direction);

    // Squared distance from center to ray
    let L2 = dot(L, L);
    let d2 = L2 - t_ca * t_ca;

    let r2 = sphere.radius * sphere.radius;

    // Ray misses the sphere
    if (d2 > r2)
    {
        return Interval(false, 0.0, 0.0);
    }

    // Half chord distance inside sphere
    let t_hc = sqrt(r2 - d2);

    // Entry and exit distances
    let t_start = t_ca - t_hc;
    let t_end  = t_ca + t_hc;

    // Entire sphere behind the camera
    if (t_end < 0.0)
    {
        return Interval(false, 0.0, 0.0);
    }

    // If origin is inside the sphere, t_start < 0
    let t_start_clamped = max(t_start, 0.0);

    return Interval(true, t_start_clamped, t_end);
}

fn intersect_volume(ray: Ray, volume: Volume) -> Interval
{
    if (volume.geometry_type == 0u)
    {
        return intersect_sphere(ray, volume.sphere);
    }
    else
    {
        // Not supported shape
        return Interval(false, 0.0, 0.0);
    }
}