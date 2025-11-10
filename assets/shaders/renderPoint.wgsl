struct CameraUniform {
    view: mat4x4f,
    proj: mat4x4f,
    viewProjection: mat4x4f,
    inverseViewProjection: mat4x4f,
    viewport: vec2f,
    focal: vec2f,
    translation: vec3f,
}

struct Transform {
    matrixWorld: mat4x4f,
}

@group(0) @binding(0) var<uniform> camera : CameraUniform;
@group(0) @binding(1) var<uniform> basePointSize : f32;
@group(0) @binding(2) var<uniform> clodFactor : f32;

@group(1) @binding(0) var<storage, read> transform : Transform;
@group(1) @binding(1) var<uniform> spacing : f32;


struct VertexInput {
    @location(0) position: vec3f,
    @location(1) color: u32,
    @builtin(vertex_index) vertexIndex: u32,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
    @location(1) visible: f32,
};

const quadCorners = array<vec2f, 6>(
    vec2f(-0.005, -0.005),
    vec2f( 0.005, -0.005),
    vec2f(-0.005,  0.005),
    vec2f( 0.005, -0.005),
    vec2f( 0.005,  0.005),
    vec2f(-0.005,  0.005)
);

fn unpackColor(c: u32) -> vec4f {
    let r = f32((c      ) & 0xFFu) / 255.0;
    let g = f32((c >>  8) & 0xFFu) / 255.0;
    let b = f32((c >> 16) & 0xFFu) / 255.0;
    let a = f32((c >> 24) & 0xFFu) / 255.0;
    return vec4f(r, g, b, a);
}
@vertex
fn vs_main(in: VertexInput) -> VertexOutput {
    var out: VertexOutput;

    // let baseSize = 50.0; // 50cm
    let worldPosition = (transform.matrixWorld * vec4f(in.position, 1.0)).xyz;

    // Distance-based LOD
    let dist = length(camera.translation - worldPosition);
    let targetSpacing = dist * 0.003; // TODO: parameter

    // Screen-center falloff
    let clip = camera.viewProjection * vec4f(worldPosition, 1.0);
    let ndc = clip.xyz / clip.w;
    let dc = length(ndc.xy);
    let a = 0.5;
    let minDensity = 0.5;
    let densityFactor = max(1.0 - a * dc, minDensity);
    let effectiveSpacing = targetSpacing / densityFactor;

    // --- LOD ratio for visualization ---
    let lodRatio = clamp(spacing / effectiveSpacing, 0.0, 1.0);

    // --- Randomized CLOD dithering ---
    let hashVal = fract(sin(dot(worldPosition.xy, vec2f(12.9898, 78.233))) * 43758.5453);
    if (hashVal > lodRatio) {
        out.position = vec4f(0.0, 0.0, 0.0, 0.0);
        out.color = vec4f(0.0);
        out.visible = 0.0;
        return out;
    }

    // Visibility
    out.visible = 1.0;

    // Billboard math
    let worldUp = vec3f(0.0, 1.0, 0.0);
    let pointToCamera = normalize(camera.translation - worldPosition);
    let right = normalize(cross(pointToCamera, worldUp));
    let up = cross(right, pointToCamera);
    let scale = basePointSize + dist * clodFactor;
    let offset = (right * quadCorners[in.vertexIndex].x + up * quadCorners[in.vertexIndex].y) * scale;
    let finalPosition = worldPosition + offset;

    out.position = camera.viewProjection * vec4f(finalPosition, 1.0);

    // Blue, Red gradient
    // low LOD (coarse): blue, high LOD (fine): red
    let color = mix(vec3f(0.0, 0.2, 1.0), vec3f(1.0, 0.1, 0.0), lodRatio);
     out.color = vec4f(color, 1.0);

    out.color = unpackColor(in.color);

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    if (in.visible <= 0.5) {
        discard;
    }
    return in.color;
}
