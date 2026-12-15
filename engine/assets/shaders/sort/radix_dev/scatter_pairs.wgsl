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
override INVOCATION_WORDS: u32 = (WORKGROUP_INVOCATIONS + 31u) / 32u;

var<workgroup> bucketInvocationMatrix: array<atomic<u32>,
    HISTOGRAM_BUCKETS * INVOCATION_WORDS>; // flattened matrix

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn scatterPairs(@builtin(local_invocation_index) lidx: u32) {
    let key: u32 = srcKeys[lidx];
    // First pass builds the values from lidx directly.
    let value: u32 = select(srcValues[lidx], lidx, PASS_INDEX == 0u);
    let keyShifted: u32 = key >> (PASS_INDEX * BITS_PER_PASS);
    let bucketMask = HISTOGRAM_BUCKETS - 1u;
    let bucket: u32 = keyShifted & bucketMask;

    // Build the flattened matrix, so we can calculate the rank later.
    let matrixIndex: u32 = bucket * INVOCATION_WORDS + lidx / 32u;
    atomicOr(&bucketInvocationMatrix[matrixIndex], 1u << (lidx % 32u));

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

    let destination: u32 = histograms[bucket] + rank;
    dstValues[destination] = value;
    dstKeys[destination] = key;
}