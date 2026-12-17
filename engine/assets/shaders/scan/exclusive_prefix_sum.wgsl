@group(0) @binding(0) var<storage, read_write> items: array<u32>;
@group(0) @binding(1) var<storage, read_write> workgroupAggregates: array<u32>;

// Tunable.
override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32 = 1;
override ITEMS_PER_INVOCATION: u32;

// Derived (calculated).
override WORKGROUP_INVOCATIONS = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override ITEMS_PER_WORKGROUP = WORKGROUP_INVOCATIONS * ITEMS_PER_INVOCATION;

var<workgroup> invocationInclusivePrefixSums: array<u32, WORKGROUP_INVOCATIONS>;

// Scans the workgroup's invocation sums (Hillis-Steele).
fn workgroupExclusivePrefixSum(lidx: u32, invocationSum: u32) -> u32 {
    invocationInclusivePrefixSums[lidx] = invocationSum;

    workgroupBarrier();

    for (var stride: u32 = 1u; stride < WORKGROUP_INVOCATIONS; stride *= 2u) {
        var add: u32 = 0u;
        if (lidx >= stride) {
            add = invocationInclusivePrefixSums[lidx - stride];
        }
        workgroupBarrier();
        invocationInclusivePrefixSums[lidx] += add;
        workgroupBarrier();
    }

    return invocationInclusivePrefixSums[lidx] - invocationSum;
}

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn scanItems(@builtin(workgroup_id) wid: vec3<u32>,
    @builtin(local_invocation_index) lidx: u32) {

    let itemCount = arrayLength(&items);
    let firstItemIdx: u32 = wid.x * ITEMS_PER_WORKGROUP +
        lidx * ITEMS_PER_INVOCATION;

    var invocationSum: u32 = 0u;
    for (var itemIdx: u32 = firstItemIdx;
        itemIdx < firstItemIdx + ITEMS_PER_INVOCATION; itemIdx++) {
        if (itemIdx < itemCount) {
            invocationSum += items[itemIdx];
        }
    }

    var itemExclusivePrefixSum: u32 =
        workgroupExclusivePrefixSum(lidx, invocationSum);

    // The last invocation's inclusive prefix sum covers the whole workgroup.
    if (lidx == WORKGROUP_INVOCATIONS - 1u) {
        workgroupAggregates[wid.x] = invocationInclusivePrefixSums[lidx];
    }

    for (var itemIdx: u32 = firstItemIdx;
        itemIdx < firstItemIdx + ITEMS_PER_INVOCATION; itemIdx++) {
        if (itemIdx < itemCount) {
            let item: u32 = items[itemIdx];
            items[itemIdx] = itemExclusivePrefixSum;
            itemExclusivePrefixSum += item;
        }
    }
}

// Workgroup's local prefix sums + workgroup's offset = global prefix sums.
@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn addWorkgroupOffsets(@builtin(workgroup_id) wid: vec3<u32>,
    @builtin(local_invocation_index) lidx: u32) {

    let itemCount = arrayLength(&items);
    let workgroupOffset: u32 = workgroupAggregates[wid.x];
    let firstItemIdx: u32 = wid.x * ITEMS_PER_WORKGROUP +
        lidx * ITEMS_PER_INVOCATION;

    for (var itemIdx: u32 = firstItemIdx;
        itemIdx < firstItemIdx + ITEMS_PER_INVOCATION; itemIdx++) {
        if (itemIdx < itemCount) {
            items[itemIdx] += workgroupOffset;
        }
    }
}
