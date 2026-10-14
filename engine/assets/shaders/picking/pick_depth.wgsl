struct PickDepthParams {
  pixel: vec2u,
  kernelSize: u32,
}

@group(0) @binding(0) var depthTexture: texture_depth_2d;
@group(0) @binding(1) var<uniform> params: PickDepthParams;
@group(0) @binding(2) var<storage, read_write> depths: array<f32>;

@compute @workgroup_size(16, 16, 1)
fn main(@builtin(global_invocation_id) id: vec3u)
{
    if (any(id.xy >= vec2u(params.kernelSize)))
    {
        return;
    }

    let index = id.y * params.kernelSize + id.x;

    let offset = vec2i(id.xy) - vec2i(i32(params.kernelSize / 2u));
    let texel = vec2i(params.pixel) + offset;

    let lastTexel = vec2i(textureDimensions(depthTexture)) - vec2i(1);
    if (any(texel < vec2i(0)) || any(texel > lastTexel)) {
      depths[index] = 0.0;
      return;
    }

    depths[index] = textureLoad(depthTexture, texel, 0);
}
