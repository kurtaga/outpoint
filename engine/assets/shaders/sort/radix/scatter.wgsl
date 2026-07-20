// Radix sort scatter (reorder) pass: ranks each key inside its workgroup and
// writes key/value to the sorted position. Per round, every valid thread sets
// its bit in a per-digit bitmask (one bit per thread); a key's local rank is
// the count of set bits below its thread index (countOneBits), i.e. how many
// earlier keys in the block share its digit. Destination =
// prefixBlockSums[digit * workgroupCount + block] + rank.
// Ported from PlayCanvas compute-radix-sort-reorder (MIT).

#include "engine://shaders/sort/radix/counts.wgsl"

@group(0) @binding(0) var<storage, read> inputKeys: array<u32>;
@group(0) @binding(1) var<storage, read_write> outputKeys: array<u32>;
// blockSums after the prefix sum ran over it.
@group(0) @binding(2) var<storage, read> prefixBlockSums: array<u32>;
@group(0) @binding(3) var<storage, read> inputValues: array<u32>;
@group(0) @binding(4) var<storage, read_write> outputValues: array<u32>;

@group(0) @binding(5) var<uniform> counts: RadixSortCounts;

// Live element count, written by whoever knows it: the CPU for fixed
// sorts, a GPU pass (e.g. a culling pass's atomic counter) otherwise.
@group(0) @binding(6) var<storage, read> elementCount: u32;

override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32;
override THREADS_PER_WORKGROUP: u32;
override CURRENT_BIT: u32; // Digit position: 0, 4, 8, 12 (one pipeline each).
// First pass synthesizes values from GID (identity), so no fill pass is
// needed; last pass can skip the key writ+e when only values are consumed.
override IS_FIRST_PASS: u32;
override IS_LAST_PASS: u32;
override ELEMENTS_PER_THREAD: u32;
override ELEMENTS_PER_WORKGROUP: u32 =
    THREADS_PER_WORKGROUP * ELEMENTS_PER_THREAD;
// Bitmask words per digit, one thread-bit per u32 word.
override MASK_WORDS: u32 = THREADS_PER_WORKGROUP / 32u;

var<workgroup> digitMasks: array<atomic<u32>, MASK_WORDS * 16>;
// Ranks accumulated from earlier rounds, per digit.
var<workgroup> digitOffsets: array<u32, 16>;

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn main(
    @builtin(workgroup_id) w_id: vec3u,
    @builtin(num_workgroups) w_dim: vec3u,
    @builtin(local_invocation_index) TID: u32,
) {
    let WORKGROUP_ID = w_id.x + w_id.y * w_dim.x;
    let WID = WORKGROUP_ID * ELEMENTS_PER_WORKGROUP;

    let wordIdx = TID >> 5u;
    let bitIdx = TID & 31u;

    if (TID < 16u) {
        digitOffsets[TID] = 0u;
    }
    if (TID < MASK_WORDS * 16u) {
        atomicStore(&digitMasks[TID], 0u);
    }
    workgroupBarrier();


    for (var round = 0u; round < ELEMENTS_PER_THREAD; round++) {
        let GID = WID + round * THREADS_PER_WORKGROUP + TID;
        let isValid = GID < elementCount;

        let key = select(0u, inputKeys[GID], isValid);
        let digit = (key >> CURRENT_BIT) & 0xFu;

        // Pre-fetch the value before the barrier so the fetch overlaps with
        // ranking.
        let value = select(0u,
            select(inputValues[GID], GID, IS_FIRST_PASS == 1u), isValid);

        if (isValid) {
            atomicOr(&digitMasks[digit * MASK_WORDS + wordIdx], 1u << bitIdx);
        }
        workgroupBarrier();

        if (isValid) {
            // Rank = earlier rounds' count + set bits below this thread.
            let base = digit * MASK_WORDS;
            var rank = digitOffsets[digit];
            for (var w = 0u; w < wordIdx; w++) {
                rank += countOneBits(atomicLoad(&digitMasks[base + w]));
            }
            rank += countOneBits(
                atomicLoad(&digitMasks[base + wordIdx]) & ((1u << bitIdx) - 1u));

            let pid = digit * counts.workgroupCount + WORKGROUP_ID;
            let sortedPosition = prefixBlockSums[pid] + rank;

            if (IS_LAST_PASS == 0u) {
                outputKeys[sortedPosition] = key;
            }
            outputValues[sortedPosition] = value;
        }

        // Fold this round's counts into the offsets and clear the masks for
        // the next round.
        if (round < ELEMENTS_PER_THREAD - 1u) {
            workgroupBarrier();
            if (TID < 16u) {
                var count = 0u;
                for (var w = 0u; w < MASK_WORDS; w++) {
                    let idx = TID * MASK_WORDS + w;
                    count += countOneBits(atomicLoad(&digitMasks[idx]));
                    atomicStore(&digitMasks[idx], 0u);
                }
                digitOffsets[TID] += count;
            }
            workgroupBarrier();
        }
    }
}
