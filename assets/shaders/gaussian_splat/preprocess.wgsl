#include "../common/view_uniforms.wgsl"

struct Gaussian {
    position: vec3f,
    _pad0: f32,
    scale: vec3f,
    _pad1: f32,
    rotation: vec4f,
    sh_dc: u32,
    opacity: f32,
    _pad2: f32,
    _pad3: f32,
};

struct PerGaussianSplat {
    matrixWorld: mat4x4f,
}

@group(0) @binding(0) var<uniform> view: PerView;

@group(1) @binding(0) var<storage, read> gaussians: array<Gaussian>;
@group(1) @binding(1) var<storage, read> transform: PerGaussianSplat;

@group(2) @binding(0) var<storage, read_write> depths: array<f32>;

@compute @workgroup_size(256)
fn cs_main(@builtin(global_invocation_id) global_id: vec3u) {
    let i = global_id.x;
    if (i >= arrayLength(&gaussians)) {
        return;
    }

    let g = gaussians[i];

    // Transform center into view space.
    let viewPos = view.viewMatrix * transform.matrixWorld * vec4f(g.position, 1.0);

    // Depth = negative view-space z (larger = further from camera).
    // For back-to-front sorting, we want descending order (furthest first).
    let depth = -viewPos.z;

    depths[i] = depth;
}
