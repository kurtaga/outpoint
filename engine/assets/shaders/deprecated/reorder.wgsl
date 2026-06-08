@group(0) @binding(0) var<storage, read> indices : array<u32>;  

struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f,
    sh_dc: u32,
    opacity: f32,
};

@group(0) @binding(1) var<storage, read>  gaussians_in  : array<Gaussian>;
@group(0) @binding(2) var<storage, read_write> gaussians_out : array<Gaussian>;

@compute @workgroup_size(256)
fn cs_main(@builtin(global_invocation_id) id : vec3u) {
    let i = id.x;
    if (i >= arrayLength(&gaussians_in)) {
        return;
    }

    // Direct copy of struct
    gaussians_out[i] = gaussians_in[indices[i]];
}
