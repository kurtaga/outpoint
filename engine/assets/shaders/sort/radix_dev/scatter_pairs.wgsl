#include "engine://shaders/sort/radix_dev/parameters.wgsl"

@group(0) @binding(0) var<storage, read> srcKeys: array<u32>;
@group(0) @binding(1) var<storage, read> srcValues: array<u32>;
@group(0) @binding(2) var<storage, read_write> dstKeys: array<u32>;
@group(0) @binding(3) var<storage, read_write> dstValues: array<u32>;
@group(0) @binding(4) var<storage, read_write> bucketExclusivePrefixSums: array<u32>;
@group(0) @binding(5) var<uniform> parameters: RadixSortParameters;

override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32 = 1;
override BITS_PER_PASS: u32;
override KEYS_PER_INVOCATION: u32;
override PASS_INDEX: u32;

override WORKGROUP_INVOCATIONS = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override KEYS_PER_WORKGROUP = WORKGROUP_INVOCATIONS * KEYS_PER_INVOCATION;
override HISTOGRAM_BUCKETS: u32 = 1u << BITS_PER_PASS; // power of 2
override INVOCATION_WORDS: u32 = (WORKGROUP_INVOCATIONS + 31u) / 32u;

var<workgroup> bucketInvocationMatrix: array<atomic<u32>,
    HISTOGRAM_BUCKETS * INVOCATION_WORDS>; // flattened matrix

var<workgroup> previousRoundsBucketCounts: array<u32, HISTOGRAM_BUCKETS>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn scatterPairs(@builtin(workgroup_id) wid: vec3<u32>,
    @builtin(num_workgroups) workgroupCount: vec3<u32>,
    @builtin(local_invocation_index) lidx: u32) {
    for (var roundIdx = 0u; roundIdx < KEYS_PER_INVOCATION; roundIdx++) {
        let gidx: u32 = wid.x * KEYS_PER_WORKGROUP +
            roundIdx * WORKGROUP_INVOCATIONS  + lidx;
        let key: u32 = srcKeys[gidx];
        // First pass creates the values from gidx directly.
        let value: u32 = select(srcValues[gidx], gidx, PASS_INDEX == 0u);

        let keyShifted: u32 = key >> (PASS_INDEX * BITS_PER_PASS);
        let bucketMask = HISTOGRAM_BUCKETS - 1u;
        let bucket: u32 = keyShifted & bucketMask;

        // Build the flattened matrix, so we can calculate the rank later.
        let matrixIndex: u32 = bucket * INVOCATION_WORDS + lidx / 32u;
        if (gidx < parameters.keyCount) {
            // NOTE: technically we would not have to guard here,
            // as the rank only counts 1s "below" the current invocation.
            atomicOr(&bucketInvocationMatrix[matrixIndex], 1u << (lidx % 32u));
        }
        workgroupBarrier();

        var rank: u32 = 0;
        var rowStart: u32 = bucket * INVOCATION_WORDS;
        // Count up to the last word.
        for (var wordIndex: u32 = rowStart;
            wordIndex < rowStart + lidx / 32u; wordIndex++)
        {
            rank += countOneBits(atomicLoad(&bucketInvocationMatrix[wordIndex]));
        }
        // Count also the last word.
        rank += countOneBits(atomicLoad(
            &bucketInvocationMatrix[rowStart + lidx / 32u]) &
            ((1u << (lidx % 32u)) - 1u));

        let destination: u32 =
            bucketExclusivePrefixSums[bucket * workgroupCount.x + wid.x] +
            previousRoundsBucketCounts[bucket] + rank;
        if (gidx < parameters.keyCount) {
            dstValues[destination] = value;
            dstKeys[destination] = key;
        }

        workgroupBarrier();

        // TODO: do not understand this "rounds" stuff in scatter at all.
        for (var bucketIdx: u32 = lidx; bucketIdx < HISTOGRAM_BUCKETS;
            bucketIdx += WORKGROUP_INVOCATIONS)
        {
            let bucketRowStart: u32 = bucketIdx * INVOCATION_WORDS;
            for (var wordIndex: u32 = bucketRowStart;
                wordIndex < bucketRowStart + INVOCATION_WORDS; wordIndex++)
            {
                previousRoundsBucketCounts[bucketIdx] += countOneBits(
                    atomicLoad(&bucketInvocationMatrix[wordIndex]));
                atomicStore(&bucketInvocationMatrix[wordIndex], 0u);
            }
        }

        workgroupBarrier();
    }
}