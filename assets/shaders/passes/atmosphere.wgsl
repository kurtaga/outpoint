#include "../volumetric/nishita.wgsl"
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

fn depthToViewZ(depth: f32, near: f32, far: f32) -> f32
{
    // ZO projection
    return (near * far) / (far - depth * (far - near));
}

fn linearizeDepth(depth: f32, near: f32, far: f32) -> f32 {
    return (near * far) / (far - depth * (far - near));
}


fn march_absorption(ray: Ray, t_start: f32, t_end: f32) -> f32
{
    // Constant absorption coefficient
    let sigma_a: f32 = 0.004;

    // Fixed step length (IMPORTANT)
    let step_size: f32 = 2.0;
    let steps = u32(ceil((t_end - t_start) / step_size));

    var t = t_start;
    var optical_depth: f32 = 0.0;

    for (var i = 0u; i < steps; i = i + 1u)
    {
        let dt = min(step_size, t_end - t);
        optical_depth += sigma_a * dt;
        t += dt;
    }

    // Beer–Lambert law
    let T = exp(-optical_depth);

    return T;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f
{
    // Pixel represents the center of the pixel
    // NOTE: in.position is already the center of the pixel
    // TODO: check if above is true
    let pixel = floor(in.position.xy)+ vec2f(0.5);

    let uv = pixel / vec2f(f32(camera.width), f32(camera.height));

    let sampled_color = textureSample(colorTexture, colorSampler, uv).rgb;

    let ray = make_camera_ray_sibaku(pixel, camera.width, camera.height,
        camera.inverse_proj, camera.inverse_view);

    let earth_center_world = vec3f(0.0);
    let earth_center_local = earth_center_world - camera.position;

    let earth: Sphere = make_earth(earth_center_local);
    let atmosphere: Volume = make_atmosphere(earth_center_local);

    let sun: DirectionalLight = make_sun();

    let interval = intersect_atmosphere(ray, atmosphere, earth);

    if (!interval.valid)
    {
        return vec4f(sampled_color, 1.0);
    }

    let result = march_atmosphere(atmosphere, earth, sun, ray, interval.start, interval.end, 106u);

    let color = result.L + result.T * sampled_color;

    return vec4f(color, 1.0);
}