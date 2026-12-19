#include "engine://shaders/common/indirect_args.wgsl"
#include "engine://shaders/common/quad.wgsl"

@group(0) @binding(0) var<storage, read> splatCount: u32;
@group(0) @binding(1) var<storage, read_write> drawArgs: DrawIndirectArgs;

// Workgroup size of (1, 1, 1) makes only one invocation
// inside subgroup (e.g. warp) execute, others are masked off.
@compute @workgroup_size(1, 1, 1)
fn writeIndirectArgs() {
    drawArgs = DrawIndirectArgs(QUAD_VERTEX_COUNT * splatCount, 1u, 0u, 0u);
}
