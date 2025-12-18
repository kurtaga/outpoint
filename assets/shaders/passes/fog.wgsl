#include "../volumetric/ray.wgsl"
#include "../volumetric/volume.wgsl"
#include "../volumetric/density.wgsl"
#include "../volumetric/integrator.wgsl"
#include "../uniforms/camera_uniform.wgsl"

@group(0) @binding(0) var<uniform> camera : CameraUniform;

@group(0) @binding(1) var depthTexture : texture_depth_2d;

@group(0) @binding(2) var depthSampler : sampler;

@group(0) @binding(3) var colorTexture : texture_2d<f32>;

@group(0) @binding(4) var colorSampler : sampler;

struct VertexInput
{
    @builtin(vertex_index) vertexIndex: u32,
}

struct VertexOutput
{
    @builtin(position) position: vec4f,
    // @location(0) uv : vec2f,
};

@vertex
fn vs_main(in: VertexInput) -> VertexOutput
{
    // Fullscreen triangle in clip space 
    var pos = array<vec2f, 3>(
        vec2f(-1.0, -3.0),
        vec2f( 3.0,  1.0),
        vec2f(-1.0,  1.0),
    );

    var out : VertexOutput;

    out.position = vec4f(pos[in.vertexIndex], 0.0, 1.0);
    // Map clip-space x,y to uv in [0,1] if you need it later
    // out.uv = pos[in.vertexIndex] * 0.5 + vec2f(0.5, 0.5);

    return out;
}

struct FragmentInput
{
    @builtin(position) position : vec4f,
}

// fn linearizeDepth(z: f32, near: f32, far: f32) -> f32
// {
//     let clipZ = z * 2.0 - 1.0;
//     let linearDepth = 2.0 * near * far / (far + near - clipZ * (far - near));
//     return linearDepth;
// }

fn depthToWorldPosition(
    pixel: vec2<f32>,
    depth: f32,
    screenSize: vec2<f32>,
    inverseViewProjection: mat4x4<f32>
) -> vec3<f32>
{
    // 1. Convert pixel coords → NDC
    let ndc_x = (pixel.x / screenSize.x) * 2.0 - 1.0;
    let ndc_y = 1.0 - (pixel.y / screenSize.y) * 2.0; // flip Y
    let ndc_z = depth; // depth buffer is already NDC depth in WebGPU (0..1)

    let ndc = vec4<f32>(ndc_x, ndc_y, ndc_z, 1.0);

    // 2. Unproject from NDC → world space
    let world4 = inverseViewProjection * ndc;

    // 3. Perspective divide
    return world4.xyz / world4.w;
}


@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f
{
    // Pixel represents the center of the pixel
    // NOTE: in.position is already the center of the pixel
    // TODO: check if above is true
    let pixel = in.position.xy;

    let uv = pixel / vec2f(f32(camera.width), f32(camera.height));

    let sampled_depth = textureSample(depthTexture, depthSampler, uv);
    let sampled_color = textureSample(colorTexture, colorSampler, uv).rgb;

    let depth_world_position = depthToWorldPosition(pixel, sampled_depth,
    vec2<f32>(f32(camera.width), f32(camera.height)), camera.inverseViewProjection);

    let cam_pos     = camera.position;
    let cam_forward = camera.forward;
    let cam_up      = camera.up;
    let fov_y       = camera.fov_y;

    let ray = make_camera_ray(
        pixel,
        camera.width,
        camera.height,
        camera.inverseViewProjection,
        cam_pos,
    );

    let sphere_center = vec3f(0.0, 0.0, 0.0);
    let sphere_radius = RA;

    let volume = make_sphere(sphere_center, sphere_radius);

    let interval = intersect_volume(ray, volume);

    //var color = vec3f(255.0, 0.0, 0.0);
    if (!interval.valid)
    {
        // // Length of the ray segment inside the sphere
        // let thickness = interval.t_end - interval.t_start;

        // // Scale it to something reasonable for visualization
        // let scale = 0.202; // tweak this
        // let intensity = clamp(thickness * scale, 0.0, 1.0);

        // color = vec3f(intensity);
        return vec4f(sampled_color, 1.0);
    }

    let t_depth = length(depth_world_position - camera.position);
    let t_end_clamped = min(interval.end, t_depth);


    if (t_end_clamped <= interval.start)
    {
         return vec4f(sampled_color, 1.0);
    }

    let result = march(volume, ray, interval.start, t_end_clamped, 106u);

    let color = result.L + result.T * sampled_color;

    return vec4f(color, 1.0);
}