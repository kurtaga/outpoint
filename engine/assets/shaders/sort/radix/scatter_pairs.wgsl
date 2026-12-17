#include "engine://shaders/sort/radix/parameters.wgsl"

@group(0) @binding(0) var<uniform> parameters: RadixSortParameters;
@group(0) @binding(1) var<storage, read> srcKeys: array<u32>;
@group(0) @binding(2) var<storage, read> srcValues: array<u32>;
@group(0) @binding(3) var<storage, read_write> dstKeys: array<u32>;
@group(0) @binding(4) var<storage, read_write> dstValues: array<u32>;
@group(0) @binding(5) var<storage, read_write> workgroupOffsets: array<u32>;

// Tunable.
override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32 = 1;
override BITS_PER_PASS: u32;
override KEYS_PER_INVOCATION: u32;
override PASS_INDEX: u32; // set per pass

// Derived (calculated).
override WORKGROUP_INVOCATIONS = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override KEYS_PER_WORKGROUP = WORKGROUP_INVOCATIONS * KEYS_PER_INVOCATION;
override BUCKETS_PER_HISTOGRAM: u32 = 1u << BITS_PER_PASS; // power of 2
override WORDS_PER_BALLOT: u32 = (WORKGROUP_INVOCATIONS + 31u) / 32u;

// In general a ballot is a device used to cast votes in an election.
// Here, every invocation "votes" (write down 1) for the buckets
// its key was counted in while building the workgroup's histogram.
// For calculating rank across invocations inside one round of a workgroup.
var<workgroup> workgroupBallots: array<atomic<u32>,
    BUCKETS_PER_HISTOGRAM * WORDS_PER_BALLOT>; // flattened matrix

// For calculating rank across invocations
// inside one workgroup (across all rounds).
var<workgroup> roundOffsets: array<u32, BUCKETS_PER_HISTOGRAM>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn scatterPairs(@builtin(workgroup_id) wid: vec3<u32>,
    @builtin(num_workgroups) workgroupCount: vec3<u32>,
    @builtin(local_invocation_index) lidx: u32) {
    let firstKeyIdx: u32 = wid.x * KEYS_PER_WORKGROUP;

    // Workgroup early exit.
    if (firstKeyIdx >= parameters.keyCount) {
        return;
    }

    for (var roundIdx = 0u; roundIdx < KEYS_PER_INVOCATION; roundIdx++) {
        let keyIdx: u32 = firstKeyIdx + roundIdx * WORKGROUP_INVOCATIONS + lidx;
        let hasKey: bool = keyIdx < parameters.keyCount;
        let key: u32 = srcKeys[keyIdx];
        // First pass creates the values from keyIdx directly.
        let value: u32 = select(srcValues[keyIdx], keyIdx, PASS_INDEX == 0u);

        let keyShifted: u32 = key >> (PASS_INDEX * BITS_PER_PASS);
        let bucketMask = BUCKETS_PER_HISTOGRAM - 1u;
        let bucket: u32 = keyShifted & bucketMask;

        // Build the flattened matrix, so we can calculate
        // the rank inside this round later.
        let firstWordIdx: u32 = bucket * WORDS_PER_BALLOT;
        let invocationWordIdx: u32 = firstWordIdx + lidx / 32u;
        if (hasKey) {
            // NOTE: technically we would not have to guard here,
            // as the rank only counts 1s "below" the current invocation.
            atomicOr(&workgroupBallots[invocationWordIdx], 1u << (lidx % 32u));
        }
        workgroupBarrier();

        var invocationOffset: u32 = 0; // also known as rank
        // Count up to the last word.
        for (var wordIdx: u32 = firstWordIdx;
            wordIdx < invocationWordIdx; wordIdx++)
        {
            invocationOffset += countOneBits(
                atomicLoad(&workgroupBallots[wordIdx]));
        }
        // Count also the last word.
        invocationOffset += countOneBits(atomicLoad(
            &workgroupBallots[invocationWordIdx]) &
            ((1u << (lidx % 32u)) - 1u));

        let dstIdx: u32 = workgroupOffsets[bucket * workgroupCount.x + wid.x] +
            roundOffsets[bucket] + invocationOffset;
        if (hasKey) {
            dstValues[dstIdx] = value;
            dstKeys[dstIdx] = key;
        }

        workgroupBarrier();

        // Walk over rows of the ballot matrix (rows are buckets).
        // There can theoretically be more rows than workgroup's invocations,
        // this is why we loop.
        // However bucketIdx is basically selected row of the matrix.
        for (var bucketIdx: u32 = lidx; bucketIdx < BUCKETS_PER_HISTOGRAM;
            bucketIdx += WORKGROUP_INVOCATIONS)
        {
            // Now that we selected the row, we loop through all its words
            // in that row (each word holds the bits of 32 invocations).
            for (var wordIdx: u32 = bucketIdx * WORDS_PER_BALLOT;
                wordIdx < (bucketIdx + 1u) * WORDS_PER_BALLOT; wordIdx++)
            {
                // Count all votes (1s) in this row, for next round to take
                // them into account.
                roundOffsets[bucketIdx] += countOneBits(
                    atomicLoad(&workgroupBallots[wordIdx]));
                // Also clear the ballot for the next round.
                atomicStore(&workgroupBallots[wordIdx], 0u);
            }
        }

        workgroupBarrier();
    }
}