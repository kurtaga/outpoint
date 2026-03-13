struct EdlParams {
    strength: f32,
    radius: f32,
    pixelSize: vec2f,  // 1.0 / vec2f(width, height)
    near: f32,
    far: f32,
    _pad0: f32,
    _pad1: f32,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) uv: vec2f,
}

@group(0) @binding(0) var colorTexture: texture_2d<f32>;
@group(0) @binding(1) var depthTexture: texture_depth_2d;
@group(0) @binding(2) var nearestSampler: sampler;
@group(0) @binding(3) var<uniform> params: EdlParams;

const NEIGHBORS = array<vec2f, 8>(
    vec2f(-1.0,  0.0),
    vec2f( 1.0,  0.0),
    vec2f( 0.0, -1.0),
    vec2f( 0.0,  1.0),
    vec2f(-1.0, -1.0),
    vec2f( 1.0, -1.0),
    vec2f(-1.0,  1.0),
    vec2f( 1.0,  1.0),
);

@vertex
fn vs_main(@builtin(vertex_index) id: u32) -> VertexOutput {
    var out: VertexOutput;

    let uv = vec2f(f32((id << 1u) & 2u), f32(id & 2u));

    out.position = vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
    out.uv = vec2f(uv.x, 1.0 - uv.y);  // flip Y for texture coords

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    let accum = textureSampleLevel(colorTexture, nearestSampler, in.uv, 0.0);

    // Resolve color: normalize if accumulated, otherwise background white.
    var color = vec3f(1.0, 1.0, 1.0);
    if (accum.a >= 0.001) {
        color = accum.rgb / accum.a;
    }

    // Linearize depth: convert from [0,1] depth buffer to eye-space distance.
    let rawCenter = textureSampleLevel(depthTexture, nearestSampler, in.uv, 0);
    let centerLinear = params.near * params.far /
        (params.far - rawCenter * (params.far - params.near));
    let centerLog = log2(centerLinear);

    var response = 0.0;
    for (var i = 0u; i < 8u; i++) {
        let offset = NEIGHBORS[i] * params.radius * params.pixelSize;
        let rawNeighbor = textureSampleLevel(depthTexture, nearestSampler,
            in.uv + offset, 0);
        let neighborLinear = params.near * params.far /
            (params.far - rawNeighbor * (params.far - params.near));
        let neighborLog = log2(neighborLinear);
        response += max(0.0, centerLog - neighborLog);
    }
    response /= 8.0;

    let shade = exp(-response * 300.0 * params.strength);

    return vec4f(color * shade, 1.0);
}