struct CameraUniform {
    view: mat4x4f,
    proj: mat4x4f,
    viewProjection: mat4x4f,
    inverseViewProjection: mat4x4f,
    viewport: vec2f, // width, height
    focal: vec2f,    // fx, fy
    translation: vec3f,
};

// Gaussian centers (positions)
struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f,
    sh_dc: u32,
    opacity: f32,
};

struct Transform {
    matrixWorld: mat4x4f,
}

@group(0) @binding(0) var<uniform> camera : CameraUniform;

// Input buffer: all Gaussians
@group(1) @binding(0) var<storage, read> gaussians : array<Gaussian>;
@group(1) @binding(1) var<storage, read> transform : Transform;

@group(2) @binding(0) var<storage, read_write> depths : array<f32>;

// Each workgroup processes 1 splat
@compute @workgroup_size(256)
fn cs_main(@builtin(global_invocation_id) global_id : vec3u) {
    let i = global_id.x;
    if (i >= arrayLength(&gaussians)) {
        return;
    }

    let g = gaussians[i];

    // Transform center into view space
    let viewPos = camera.view * transform.matrixWorld * vec4f(g.position, 1.0);

    // Depth = camera-space z (positive forward, or take -z depending on convention)
    let depth = -viewPos.z;

    // Write out depth + index
    depths[i]= depth;
}
