#include "engine://shaders/sort/radix/parameters.wgsl"

@group(0) @binding(0) var<uniform> parameters: RadixSortParameters;
@group(0) @binding(1) var<storage, read> srcKeys: array<u32>;
@group(0) @binding(5) var<storage, read_write> histograms: array<u32>;

// Tunable.
override WORKGROUP_SIZE_X: u32;
// TODO: support 2D dispatch.
override WORKGROUP_SIZE_Y: u32 = 1;
override BITS_PER_PASS: u32;
override KEYS_PER_INVOCATION: u32;
override PASS_INDEX: u32; // set per pass

// Derived (calculated).
override WORKGROUP_INVOCATIONS: u32 = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override KEYS_PER_WORKGROUP: u32 = WORKGROUP_INVOCATIONS * KEYS_PER_INVOCATION;
override BUCKETS_PER_HISTOGRAM: u32 = 1u << BITS_PER_PASS; // power of 2

// Use workgroup memory for this workgroup's histogram as workgroup atomics
// should be much cheaper than storage atomics. Workgroup memory is also
// zeroed at the start of every dispatch for free (no need to clear).
// TODO: research if workgroup memory is really zero at the start.
// There might be some speed toggles on Dawn that disable that.
// In that case we might need to clear it at the end manually.
var<workgroup> workgroupHistogram: array<atomic<u32>, BUCKETS_PER_HISTOGRAM>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn buildHistograms(@builtin(workgroup_id) workgroupId: vec3<u32>,
    @builtin(num_workgroups) workgroupCount: vec3<u32>,
    @builtin(local_invocation_index) invocationIndex: u32) {
    let firstKeyIndex: u32 = workgroupId.x * KEYS_PER_WORKGROUP;

    // Workgroup early exit.
    if (firstKeyIndex >= parameters.keyCount) {
        // Buckets are interleaved wg1A, wg2A, ... wgnA.
        // This is why early exited workgroups need to write 0.
        // Otherwise there would be stale data, and the scan would
        // compute wrong prefix sums for current key count.
        for (var bucketIndex: u32 = invocationIndex;
            bucketIndex < BUCKETS_PER_HISTOGRAM;
            bucketIndex += WORKGROUP_INVOCATIONS) {
            histograms[bucketIndex * workgroupCount.x + workgroupId.x] = 0u;
        }

        return;
    }

    // Build this workgroup's histogram.
    // Each invocation (thread) has multiple rounds (works on multiple keys),
    // to reduce the number of total workgroups.
    for (var roundIndex: u32 = 0u;
        roundIndex < KEYS_PER_INVOCATION; roundIndex++) {
        let keyIndex: u32 = firstKeyIndex +
            roundIndex * WORKGROUP_INVOCATIONS + invocationIndex;
        if (keyIndex < parameters.keyCount) {
            let key: u32 = srcKeys[keyIndex];

            let keyShifted: u32 = key >> (PASS_INDEX * BITS_PER_PASS);
            let bucketMask: u32 = BUCKETS_PER_HISTOGRAM - 1u;
            let bucket: u32 = keyShifted & bucketMask;
            atomicAdd(&workgroupHistogram[bucket], 1u);
        }
    }

    // Wait for this workgroup's histogram to be complete.
    workgroupBarrier();

    // Copy this workgroup's histogram to storage.
    for (var bucketIndex: u32 = invocationIndex;
        bucketIndex < BUCKETS_PER_HISTOGRAM;
        bucketIndex += WORKGROUP_INVOCATIONS)
    {
        // Copy this workgroup's histogram to storage in bucket-major order.
        // First bucket A of all workgroups (wg1_A, wg2_A, ...),
        // then bucket B (wg1_B, wg2_B, ...), and so on...
        histograms[bucketIndex * workgroupCount.x + workgroupId.x] =
            atomicLoad(&workgroupHistogram[bucketIndex]);
    }
}