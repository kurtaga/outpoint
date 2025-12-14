#include "../uniforms/camera_uniform.wgsl"
#include "../uniforms/transform_uniform.wgsl"
#include "../utils.wgsl"

@group(0) @binding(0) var<uniform> camera : CameraUniform;
@group(1) @binding(0) var<storage, read> transform : TransformUniform;

@group(2) @binding(0) var meshTexture : texture_2d<f32>;
@group(2) @binding(1) var meshSampler : sampler;

struct VertexInput
{
    @location(0) position : vec3f,
    @location(1) normal   : vec3f,
    @location(2) uv       : vec2f,
    @location(3) rgba     : u32,
};

struct VertexOutput
{
    @builtin(position) position : vec4f,
    @location(0) uv     : vec2f,
    @location(1) color  : vec4f,
};

@vertex
fn vs_main(in: VertexInput) -> VertexOutput
{
    var out: VertexOutput;

    let worldPos = transform.matrixWorld * vec4f(in.position, 1.0);
    out.position = camera.viewProjection * worldPos;

    out.uv = in.uv;
    out.color = unpack_rgba(in.rgba);

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f
{
    let texColor = textureSample(meshTexture, meshSampler, in.uv);
    return texColor;
}