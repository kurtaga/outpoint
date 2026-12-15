@group(0) @binding(0) var<storage, read> srcKeys: array<u32>;
@group(0) @binding(1) var<storage, read> srcValues: array<u32>;
@group(0) @binding(2) var<storage, read_write> dstKeys: array<u32>;
@group(0) @binding(3) var<storage, read_write> dstValues: array<u32>;
@group(0) @binding(4) var<storage, read_write> histograms: array<u32>;

override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32 = 1;
override BITS_PER_PASS: u32;
override PASS_INDEX: u32;

override WORKGROUP_INVOCATIONS = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override HISTOGRAM_BUCKETS: u32 = 1u << BITS_PER_PASS; // power of 2

// Use workgroup memory for this workgroup's histogram as workgroup memory
// should be faster and also workgroup memory is zeroed at the start
// of every dispatch for free (no need to clear).
// TODO: research if workgroup memory is really zero at the start.
// There might be some speed toggles on Dawn that disable that.
// In that case we might need to clear it at the end manually.
// TODO: compare speed.
var<workgroup> histogram: array<atomic<u32>, HISTOGRAM_BUCKETS>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn buildHistograms(@builtin(local_invocation_index) lidx: u32) {
    let key: u32 = srcKeys[lidx];

    let keyShifted: u32 = key >> (PASS_INDEX * BITS_PER_PASS);
    let bucketMask = HISTOGRAM_BUCKETS - 1u;
    let bucket: u32 = keyShifted & bucketMask;

    // Build this workgroup's histogram.
    atomicAdd(&histogram[bucket], 1u);

    // Wait for this workgroup's histogram to be complete.
    workgroupBarrier();

    // Copy this workgroup's histogram to storage.
    for (var i: u32 = lidx; i < HISTOGRAM_BUCKETS; i += WORKGROUP_INVOCATIONS)
    {
        histograms[i] = atomicLoad(&histogram[i]);
    }

}