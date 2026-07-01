#include "../common/view.wgsl"
#include "../common/object.wgsl"

// Must match engine::Gaussian (vec3 fields align to 16, so the struct is 64B).
struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f, // quaternion (w, x, y, z)
    sh_dc: u32,
    opacity: f32,
    objectIndex: u32,
}

// Indirect draw args for the render pass; preprocess fills instanceCount.
struct DrawArgs {
    vertexCount: u32,
    instanceCount: atomic<u32>,
    firstVertex: u32,
    firstInstance: u32,
}

@group(0) @binding(0) var<uniform> view: ViewGpu;

@group(1) @binding(0) var<storage, read> objects: array<ObjectGpu>;

@group(2) @binding(0) var<storage, read> gaussians: array<Gaussian>;

@group(3) @binding(0) var<storage, read_write> keys: array<f32>;
@group(3) @binding(1) var<storage, read_write> drawArgs: DrawArgs;

// Culled/padding slots get a key smaller than any real depth, so a descending
// sort pushes them past instanceCount and they are never drawn.
const SENTINEL: f32 = -3.0e38;

@compute @workgroup_size(256)
fn cs_main(@builtin(global_invocation_id) id: vec3u) {
    let i = id.x;
    if (i >= arrayLength(&keys)) {
        return; // beyond the padded (power-of-two) sort range
    }

    // Padding slots past the live pool extent.
    if (i >= arrayLength(&gaussians)) {
        keys[i] = SENTINEL;
        return;
    }

    let g = gaussians[i];

    // Degenerate / empty (also catches freed holes that happen to be zeroed).
    if (g.opacity <= 0.0 || g.scale.x <= 0.0) {
        keys[i] = SENTINEL;
        return;
    }

    let model = objects[g.objectIndex].localToWorldMatrix;
    let viewPos = view.viewMatrix * model * vec4f(g.position, 1.0);

    // View space looks down -z; cull anything at or behind the camera.
    if (viewPos.z >= 0.0) {
        keys[i] = SENTINEL;
        return;
    }

    // Loose frustum cull (with margin so partially-visible splats survive).
    let clip = view.projectionMatrix * viewPos;
    let mrg = clip.w * 1.3;
    if (clip.x < -mrg || clip.x > mrg || clip.y < -mrg || clip.y > mrg) {
        keys[i] = SENTINEL;
        return;
    }

    keys[i] = -viewPos.z; // distance in front of camera; larger = farther
    atomicAdd(&drawArgs.instanceCount, 1u);
}
