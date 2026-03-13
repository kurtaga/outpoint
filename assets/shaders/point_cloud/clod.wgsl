struct Point {
    position: vec3f,
    color: u32,
}

struct ClodUniforms {
    viewProjectionMatrix: mat4x4f,
    localToCameraMatrix: mat4x4f,
    forward: vec3f,
    _pad0: f32,
    up: vec3f,
    _pad1: f32,
    pointSpacingMeters: f32,
    pointCount: u32,
    _pad2: f32,
    _pad3: f32,
}

struct DrawIndirectArgs {
    vertexCount: u32,
    instanceCount: atomic<u32>,
    firstVertex: u32,
    firstInstance: u32,
}

@group(0) @binding(0) var<uniform> uniforms: ClodUniforms;
@group(0) @binding(1) var<storage, read> inputPoints: array<Point>;
@group(0) @binding(2) var<storage, read_write> outputPoints: array<Point>;
@group(0) @binding(3) var<storage, read_write> drawArgs: DrawIndirectArgs;

@compute @workgroup_size(256)
fn cs_main(@builtin(global_invocation_id) id: vec3u) {
    let index = id.x;
    if (index >= uniforms.pointCount) {
        return;
    }

    let point = inputPoints[index];

    // Transform to camera-relative world space.
    let worldPosition = (uniforms.localToCameraMatrix * vec4f(point.position, 1.0)).xyz;

    // Distance-based LOD (camera is at origin in camera-relative space).
    let dist = length(worldPosition);
    let targetSpacing = max(dist * 0.002, 1.25);

    // Screen-center falloff: higher density at screen center.
    let clip = uniforms.viewProjectionMatrix * vec4f(worldPosition, 1.0);
    let ndc = clip.xyz / clip.w;
    let dc = length(ndc.xy);
    let densityFalloff = 0.5;
    let minDensity = 0.5;
    let densityFactor = max(1.0 - densityFalloff * dc, minDensity);
    let effectiveSpacing = targetSpacing / densityFactor;

    // LOD ratio: how much of this tile's points should be visible.
    let lodRatio = clamp(uniforms.pointSpacingMeters / effectiveSpacing, 0.0, 1.0);

    // Randomized CLOD dithering (cheap hash, no sin).
    let hashVal = fract(dot(point.position, vec3f(127.1, 311.7, 74.7)) * 43758.5453);
    if (hashVal > lodRatio) {
        return;
    }

    // Point passed CLOD test — append to output buffer.
    let outIndex = atomicAdd(&drawArgs.instanceCount, 1u);
    outputPoints[outIndex] = point;
}
