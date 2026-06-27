#include "../common/view.wgsl"
#include "../common/object.wgsl"

struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f,
    sh_dc: u32,
    opacity: f32,
    objectIndex: u32,
}

@group(0) @binding(0) var<uniform> view: ViewGpu;
@group(1) @binding(0) var<storage, read> objects: array<ObjectGpu>;

// group 2: the whole splat pool. group 3: per-view sort keys (depths).
@group(2) @binding(0) var<storage, read> gaussians: array<Gaussian>;
@group(3) @binding(0) var<storage, read_write> depths: array<f32>;

@compute @workgroup_size(256)
fn cs_main(@builtin(global_invocation_id) id: vec3u) {
    let i = id.x;
    if (i >= arrayLength(&gaussians)) {
        return;
    }

    let g = gaussians[i];
    let model = objects[g.objectIndex].localToWorldMatrix;
    let worldPosition = model * vec4f(g.position, 1.0);
    let viewPosition = view.viewMatrix * worldPosition;

    depths[i] = -viewPosition.z;
}
