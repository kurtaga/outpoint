// Radix sort histogram pass, 4-bit digits (16 buckets). Each thread walks
// ELEMENTS_PER_THREAD keys, counting digits into a shared-memory histogram
// with atomics. Counts are written digit-major
// (blockSums[digit * workgroupCount + block]) so one flat prefix sum over
// blockSums yields each digit's global start and per-block offset at once.
// Ported from PlayCanvas compute-radix-sort-4bit (MIT).

#include "engine://shaders/sort/radix/counts.wgsl"

@group(0) @binding(0) var<storage, read> input: array<u32>;
@group(0) @binding(1) var<storage, read_write> blockSums: array<u32>;

@group(0) @binding(2) var<uniform> counts: RadixSortCounts;

// Live element count, written by whoever knows it: the CPU for fixed
// sorts, a GPU pass (e.g. a culling pass's atomic counter) otherwise.
@group(0) @binding(3) var<storage, read> elementCount: u32;

override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32;
override THREADS_PER_WORKGROUP: u32;
override CURRENT_BIT: u32; // Digit position: 0, 4, 8, 12 (one pipeline each).
override ELEMENTS_PER_THREAD: u32;
override ELEMENTS_PER_WORKGROUP: u32 =
    THREADS_PER_WORKGROUP * ELEMENTS_PER_THREAD;

var<workgroup> histogram: array<atomic<u32>, 16>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn main(@builtin(workgroup_id) w_id: vec3u,
    @builtin(num_workgroups) w_dim: vec3u,
    @builtin(local_invocation_index) TID: u32,
) {
    let WORKGROUP_ID = w_id.x + w_id.y * w_dim.x;
    let WID = WORKGROUP_ID * ELEMENTS_PER_WORKGROUP;

    if (TID < 16u) {
        atomicStore(&histogram[TID], 0u);
    }
    workgroupBarrier();


    for (var r = 0u; r < ELEMENTS_PER_THREAD; r++) {
        let GID = WID + r * THREADS_PER_WORKGROUP + TID;
        let isValid =
            GID < elementCount && WORKGROUP_ID < counts.workgroupCount;

        if (isValid) {
            let key = input[GID];
            let digit = (key >> CURRENT_BIT) & 0xFu;
            atomicAdd(&histogram[digit], 1u);
        }
    }
    workgroupBarrier();

    // Digit-major write: row = digit, column = block.
    if (TID < 16u && WORKGROUP_ID < counts.workgroupCount) {
        blockSums[TID * counts.workgroupCount + WORKGROUP_ID] =
            atomicLoad(&histogram[TID]);
    }
}
