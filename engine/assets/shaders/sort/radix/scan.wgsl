// Parallel exclusive prefix sum (scan), Blelloch up-sweep/down-sweep.
// Hierarchical: reduce_downsweep scans each workgroup's chunk in place and
// emits the chunk total to blockSums; the driver recursively scans blockSums,
// then add_block_sums folds each parent prefix back into its chunk.
// Ported from PlayCanvas compute-prefix-sum (MIT), based on "Parallel Prefix
// Sum (Scan) with CUDA" (GPU Gems 3, ch. 39).
#include "engine://shaders/sort/radix/counts.wgsl"

@group(0) @binding(0) var<storage, read_write> elements: array<u32>;
@group(0) @binding(1) var<storage, read_write> blockSums: array<u32>;
@group(0) @binding(2) var<uniform> counts: RadixSortCounts;

override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32;
override THREADS_PER_WORKGROUP: u32;
override ELEMENTS_PER_WORKGROUP: u32; // 2 * THREADS_PER_WORKGROUP, 2 elements/thread

// var<workgroup> is shared, temporary memory, allocated automatically.
// Basically a local variable, scoped to a group
// of all threads in the workgroup instead of one thread.
// It's lifetime is one workgroup's execution.
// NOTE: fun fact, we can not name this variable "shared" as it is
// a reserved keyword, currently still unused, but WGSL reserves it
// for future (https://www.w3.org/TR/WGSL/#reserved-words).
var<workgroup> temp: array<u32, ELEMENTS_PER_WORKGROUP * 2>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn reduce_downsweep(@builtin(workgroup_id) w_id: vec3u,
    @builtin(num_workgroups) w_dim: vec3u,
    @builtin(local_invocation_index) TID: u32,
) {
    let WORKGROUP_ID = w_id.x + w_id.y * w_dim.x;
    let WID = WORKGROUP_ID * THREADS_PER_WORKGROUP;
    let GID = WID + TID;

    let ELM_TID = TID * 2u;
    let ELM_GID = GID * 2u;

    temp[ELM_TID] =
        select(elements[ELM_GID], 0u, ELM_GID >= counts.elementCount);
    temp[ELM_TID + 1u] =
        select(elements[ELM_GID + 1u], 0u, ELM_GID + 1u >= counts.elementCount);

    var offset: u32 = 1u;

    // Up-sweep.
    for (var d: u32 = ELEMENTS_PER_WORKGROUP >> 1u; d > 0u; d >>= 1u) {
        workgroupBarrier();

        if (TID < d) {
            let ai = offset * (ELM_TID + 1u) - 1u;
            let bi = offset * (ELM_TID + 2u) - 1u;
            temp[bi] += temp[ai];
        }

        offset *= 2u;
    }

    // Save the workgroup total and clear the root (makes the scan exclusive).
    if (TID == 0u) {
        let lastOffset = ELEMENTS_PER_WORKGROUP - 1u;
        blockSums[WORKGROUP_ID] = temp[lastOffset];
        temp[lastOffset] = 0u;
    }

    // Down-sweep.
    for (var d: u32 = 1u; d < ELEMENTS_PER_WORKGROUP; d *= 2u) {
        offset >>= 1u;
        workgroupBarrier();

        if (TID < d) {
            let ai = offset * (ELM_TID + 1u) - 1u;
            let bi = offset * (ELM_TID + 2u) - 1u;

            let t = temp[ai];
            temp[ai] = temp[bi];
            temp[bi] += t;
        }
    }
    workgroupBarrier();

    // Copy result from temp memory to global memory.
    if (ELM_GID < counts.elementCount) {
        elements[ELM_GID] = temp[ELM_TID];
    }

    if (ELM_GID + 1u < counts.elementCount) {
        elements[ELM_GID + 1u] = temp[ELM_TID + 1u];
    }
}

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn add_block_sums(
    @builtin(workgroup_id) w_id: vec3u,
    @builtin(num_workgroups) w_dim: vec3u,
    @builtin(local_invocation_index) TID: u32,
) {
    let WORKGROUP_ID = w_id.x + w_id.y * w_dim.x;
    let WID = WORKGROUP_ID * THREADS_PER_WORKGROUP;
    let GID = WID + TID;

    let ELM_ID = GID * 2u;

    if (ELM_ID >= counts.elementCount) {
        return;
    }

    let blockSum = blockSums[WORKGROUP_ID];

    elements[ELM_ID] += blockSum;

    if (ELM_ID + 1u >= counts.elementCount) {
        return;
    }

    elements[ELM_ID + 1u] += blockSum;
}
