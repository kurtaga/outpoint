@group(0) @binding(4) var<storage, read_write> histograms: array<u32>;

override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32 = 1;
override BITS_PER_PASS: u32;

override WORKGROUP_INVOCATIONS = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override HISTOGRAM_BUCKETS: u32 = 1u << BITS_PER_PASS; // power of 2
override HISTOGRAM_BUCKETS_PER_INVOCATION: u32 =
    (HISTOGRAM_BUCKETS + WORKGROUP_INVOCATIONS - 1u) / WORKGROUP_INVOCATIONS;

var<workgroup> chunkInclusivePrefixSums: array<u32, WORKGROUP_INVOCATIONS>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn scanHistograms(@builtin(local_invocation_index) lidx: u32) {
    var chunkTotal: u32 = 0u;
    for (var idx: u32 = 0u; idx < HISTOGRAM_BUCKETS_PER_INVOCATION; idx++) {
        let bucket: u32 = lidx * HISTOGRAM_BUCKETS_PER_INVOCATION + idx;
        if (bucket < HISTOGRAM_BUCKETS) {
            chunkTotal += histograms[bucket];
        }
    }

    chunkInclusivePrefixSums[lidx] = chunkTotal;

    workgroupBarrier();

    for (var stride: u32 = 1u; stride < WORKGROUP_INVOCATIONS; stride *= 2u) {
        var add: u32 = 0u;
        if (lidx >= stride) {
            add = chunkInclusivePrefixSums[lidx - stride];
        }
        workgroupBarrier();
        chunkInclusivePrefixSums[lidx] += add;
        workgroupBarrier();
    }

    var bucketExclusivePrefixSum: u32 =
        chunkInclusivePrefixSums[lidx] - chunkTotal;
    for (var idx: u32 = 0u; idx < HISTOGRAM_BUCKETS_PER_INVOCATION; idx++) {
        let bucket: u32 = lidx * HISTOGRAM_BUCKETS_PER_INVOCATION + idx;
        if (bucket < HISTOGRAM_BUCKETS) {
            let count: u32 = histograms[bucket];
            histograms[bucket] = bucketExclusivePrefixSum;
            bucketExclusivePrefixSum += count;
        }
    }
}
