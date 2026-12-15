#include "engine://shaders/sort/radix_dev/parameters.wgsl"

@group(0) @binding(4) var<storage, read_write> bucketCounts: array<u32>;
@group(0) @binding(5) var<uniform> parameters: RadixSortParameters;

override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32 = 1;
override BITS_PER_PASS: u32;

override WORKGROUP_INVOCATIONS = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override HISTOGRAM_BUCKETS: u32 = 1u << BITS_PER_PASS; // power of 2

var<workgroup> chunkInclusivePrefixSums: array<u32, WORKGROUP_INVOCATIONS>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn scanHistograms(@builtin(local_invocation_index) lidx: u32) {

    let totalHistogramBuckets = parameters.workgroupCount * HISTOGRAM_BUCKETS;
    let histogramBucketsPerInvocation =
        (totalHistogramBuckets + WORKGROUP_INVOCATIONS - 1u) /
            WORKGROUP_INVOCATIONS;

    var chunkSum: u32 = 0u;
    for (var chunkBucketIdx: u32 = 0;
        chunkBucketIdx < histogramBucketsPerInvocation; chunkBucketIdx++) {
        let bucketIdx: u32 =
            lidx * histogramBucketsPerInvocation + chunkBucketIdx;
        if (bucketIdx < totalHistogramBuckets) {
            chunkSum += bucketCounts[bucketIdx];
        }
    }

    chunkInclusivePrefixSums[lidx] = chunkSum;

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
        chunkInclusivePrefixSums[lidx] - chunkSum;
    for (var chunkBucketIdx: u32 = 0;
        chunkBucketIdx < histogramBucketsPerInvocation; chunkBucketIdx++) {
        let bucketIdx: u32 =
            lidx * histogramBucketsPerInvocation + chunkBucketIdx;
        if (bucketIdx < totalHistogramBuckets) {
            let count: u32 = bucketCounts[bucketIdx];
            bucketCounts[bucketIdx] = bucketExclusivePrefixSum;
            bucketExclusivePrefixSum += count;
        }
    }
}
