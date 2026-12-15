@group(0) @binding(0) var<storage, read_write> srcKeys: array<u32>;
@group(0) @binding(1) var<storage, read_write> srcValues: array<u32>;
@group(0) @binding(2) var<storage, read_write> dstKeys: array<u32>;
@group(0) @binding(3) var<storage, read_write> dstValues: array<u32>;

fn load_key(i: u32, flip: bool) -> u32 {
      if (flip) { return dstKeys[i]; }
      return srcKeys[i];
}

fn store_key(i: u32, flip: bool, key: u32) {
      if (flip) { srcKeys[i] = key; }
      else { dstKeys[i] = key; }
}

fn load_value(i: u32, flip: bool) -> u32 {
   if (flip) { return dstValues[i]; }
   return srcValues[i];
}

fn store_value(i: u32, flip: bool, value: u32) {
   if (flip) { srcValues[i] = value; }
   else { dstValues[i] = value; }
}

const THREADS: u32 = 64u;
const BITS: u32 = 4u;
const BUCKETS: u32 = 1u << BITS; // power of 2
const MASK: u32 = BUCKETS - 1u;
const BUCKET_MASK_WORDS = THREADS / 32u;
// Each thread scans a chunk of consecutive buckets (rounded up, so it also
// works with fewer buckets than threads).
const BUCKETS_PER_THREAD: u32 = (BUCKETS + THREADS - 1u) / THREADS;

var<workgroup> histogram: array<atomic<u32>, BUCKETS>;
var<workgroup> prefixSum: array<u32, BUCKETS>;
var<workgroup> threadSums: array<u32, THREADS>;
// We need a table of threads x buckets, where each thread flips the bit to 1
// where it writes to a histogram. This is needed so we can calculate the rank
// of the thread. Word (u32) hs to be atomic as it holds 32 bits (for 32 threads) and
// they can write at the same time to the same word.
var<workgroup> bucketMask: array<atomic<u32>, BUCKET_MASK_WORDS * BUCKETS>;

@compute @workgroup_size(THREADS)
fn map(@builtin(local_invocation_index) lid: u32) {
    var n: u32 = arrayLength(&srcKeys);

    // Initialize values (indices).
    srcValues[lid] = lid;

    storageBarrier();

    // Passes.
    for (var p: u32 = 0; p < (32u + BITS - 1u) / BITS; p++) {
        let flip: bool = (p % 2u) == 1u;
        let d: u32 = p * BITS;

        // Clear histograms.
        for (var bucket: u32 = lid; bucket < BUCKETS; bucket += THREADS) {
            atomicStore(&histogram[bucket], 0u);
        }

        // Clear buckets mask.
        for (var word: u32 = lid; word < BUCKET_MASK_WORDS * BUCKETS; word += THREADS) {
            atomicStore(&bucketMask[word], 0u);
        }

        workgroupBarrier();

        // Build histograms.
        let key: u32 = load_key(lid, flip);
        let bucket: u32 = (key >> d) & MASK;
        atomicAdd(&histogram[bucket], 1u);
        // Save which thread wrote to this bucket, so we can calculate the rank later.
        let bucketMaskWordIndex: u32 = bucket * BUCKET_MASK_WORDS + lid / 32u;
        atomicOr(&bucketMask[bucketMaskWordIndex], 1u << (lid % 32u));

        workgroupBarrier();

        // Exclusive prefix scan, in three phases.

        // 1) Sum my chunk of buckets. Kept in a local: phase 2 overwrites
        // threadSums, and phase 3 still needs my own sum.
        var threadSum: u32 = 0u;
        for (var i: u32 = 0u; i < BUCKETS_PER_THREAD; i++) {
            let b: u32 = lid * BUCKETS_PER_THREAD + i;
            if (b < BUCKETS) {
                threadSum += atomicLoad(&histogram[b]);
            }
        }
        threadSums[lid] = threadSum;

        workgroupBarrier();

        // 2) Inclusive scan over the chunk sums (Hillis–Steele).
        for (var offset: u32 = 1u; offset < THREADS; offset *= 2u) {
            var add: u32 = 0u;
            if (lid >= offset) {
                add = threadSums[lid - offset];
            }
            workgroupBarrier();
            threadSums[lid] += add;
            workgroupBarrier();
        }

        // 3) My chunk starts after all chunks before it (inclusive minus my
        // own sum); number my buckets from there.
        var running: u32 = threadSums[lid] - threadSum;
        for (var i: u32 = 0u; i < BUCKETS_PER_THREAD; i++) {
            let b: u32 = lid * BUCKETS_PER_THREAD + i;
            if (b < BUCKETS) {
                prefixSum[b] = running;
                running += atomicLoad(&histogram[b]);
            }
        }

        workgroupBarrier();

        // Scatter.

        // Rank.
        var rank: u32 = 0;
        var base: u32 = bucket * BUCKET_MASK_WORDS;
        // Up to the last word.
        for (var wordIndex: u32 = base; wordIndex < base + lid / 32u; wordIndex++)
        {
            rank += countOneBits(atomicLoad(&bucketMask[wordIndex]));
        }
        // Last word.
        rank += countOneBits(atomicLoad(
            &bucketMask[base + lid / 32u]) & ((1u << (lid % 32u)) - 1u));

        let value: u32 = load_value(lid, flip);
        let destination: u32 = prefixSum[bucket] + rank;
        store_value(destination, flip, value);
        store_key(destination, flip, key);

        workgroupBarrier();
        storageBarrier();
    }
}