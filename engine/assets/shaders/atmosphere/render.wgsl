#include "nishita.wgsl"
#include "../common/view_uniforms.wgsl"

@group(0) @binding(0) var<uniform> view: PerView;
@group(0) @binding(1) var depthTexture: texture_depth_2d;
@group(0) @binding(2) var depthSampler: sampler;
@group(0) @binding(3) var colorTexture: texture_2d<f32>;
@group(0) @binding(4) var colorSampler: sampler;

struct VertexInput
{
    @builtin(vertex_index) vertexIndex: u32,
}

struct VertexOutput
{
    @builtin(position) position: vec4f,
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

    var out: VertexOutput;

    out.position = vec4f(pos[in.vertexIndex], 0.0, 1.0);

    return out;
}

struct FragmentInput
{
    @builtin(position) position: vec4f,
}

fn linearizeDepth(depth: f32, near: f32, far: f32) -> f32 {
    return (near * far) / (far - depth * (far - near));
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    let pixel = floor(in.position.xy) + vec2f(0.5);
    let uv = pixel / vec2f(f32(view.width), f32(view.height));

    let sampled_color = textureSample(colorTexture, colorSampler, uv).rgb;
    let sampled_depth = textureSample(depthTexture, depthSampler, uv);

    let ray = make_camera_ray_sibaku(pixel, view.width, view.height,
        view.inverseProjectionMatrix, view.inverseViewMatrix);

    // Earth center is at ECEF origin (0,0,0). Camera position is in ECEF.
    let earth_center_local = -view.position;

    let earth: Sphere = make_earth(earth_center_local);
    let atmosphere: Volume = make_atmosphere(earth_center_local);

    let sun: DirectionalLight = make_sun();

    let interval = intersect_atmosphere(ray, atmosphere, earth);
    if (!interval.valid) {
        return vec4f(sampled_color, 1.0);
    }

    // Convert depth to linear distance along ray.
    // depth == 1.0 means no geometry (sky), use full atmosphere interval.
    // depth < 1.0 means geometry exists, clamp atmosphere march to geometry depth.
    var t_end = interval.end;
    if (sampled_depth < 1.0) {
        let geometry_depth = linearizeDepth(sampled_depth, view.near, view.far);
        t_end = min(t_end, geometry_depth);
    }

    // Skip atmosphere if geometry is closer than atmosphere start.
    if (t_end <= interval.start) {
        return vec4f(sampled_color, 1.0);
    }

    let result = march_atmosphere(atmosphere, earth, sun, ray, interval.start, t_end, 106u);
    let color = result.L + result.T * sampled_color;

    return vec4f(color, 1.0);
}
