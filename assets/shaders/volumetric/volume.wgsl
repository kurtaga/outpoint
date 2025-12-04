#include "../constants.wgsl"
#include "ray.wgsl"

struct Plane
{
    normal: vec3<f32>, // normalized
    d: f32, // distance from origin along normal
};

struct Sphere
{
    center : vec3<f32>,
    radius : f32,
}

struct Volume
{
    shape_type: u32, // 0 = sphere
    sphere: Sphere,

    density_type: u32, // 0 = constant, 1 = height, 2 = noise
    sigma_a: f32, // absorption coefficient
    sigma_s: f32, // scattering coefficient

    phase_type: u32, // 0 = isotropic
};

fn make_plane(normal: vec3f, point: vec3f) -> Plane
{
    let n = normalize(normal);
    let d = -dot(n, point);

    return Plane(n, d);
}

fn make_sphere(center: vec3f, radius: f32) -> Sphere
{
    return Sphere(center, radius);
}

fn make_sphere_volume(center: vec3f, radius: f32, sigma_a: f32, sigma_s: f32) -> Volume
{
    return Volume(
        0u,
        make_sphere(center, radius),
        0u,
        sigma_a,
        sigma_s,
        0u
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
    if (volume.shape_type == 0u)
    {
        return intersect_sphere(ray, volume.sphere);
    }
    else
    {
        // Unsupported volume shape
        return Interval(false, 0.0, 0.0);
    }
}