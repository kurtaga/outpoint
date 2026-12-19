@group(0) @binding(0) var<storage, read_write> items: array<u32>;
@group(0) @binding(1) var<storage, read_write> workgroupAggregates: array<u32>;

// Tunable.
override WORKGROUP_SIZE_X: u32;
override WORKGROUP_SIZE_Y: u32 = 1;
override ITEMS_PER_INVOCATION: u32;

// Derived (calculated).
override WORKGROUP_INVOCATIONS: u32 = WORKGROUP_SIZE_X * WORKGROUP_SIZE_Y;
override ITEMS_PER_WORKGROUP: u32 =
    WORKGROUP_INVOCATIONS * ITEMS_PER_INVOCATION;

var<workgroup> invocationInclusivePrefixSums: array<u32, WORKGROUP_INVOCATIONS>;

// Scans the workgroup's invocation sums (Hillis-Steele).
fn workgroupExclusivePrefixSum(invocationIndex: u32,
    invocationSum: u32) -> u32 {
    invocationInclusivePrefixSums[invocationIndex] = invocationSum;

    workgroupBarrier();

    for (var stride: u32 = 1u; stride < WORKGROUP_INVOCATIONS; stride *= 2u) {
        var add: u32 = 0u;
        if (invocationIndex >= stride) {
            add = invocationInclusivePrefixSums[invocationIndex - stride];
        }
        workgroupBarrier();
        invocationInclusivePrefixSums[invocationIndex] += add;
        workgroupBarrier();
    }

    return invocationInclusivePrefixSums[invocationIndex] - invocationSum;
}

@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn exclusivePrefixSum(@builtin(workgroup_id) workgroupId: vec3<u32>,
    @builtin(local_invocation_index) invocationIndex: u32) {

    let itemCount: u32 = arrayLength(&items);
    let firstItemIndex: u32 = workgroupId.x * ITEMS_PER_WORKGROUP +
        invocationIndex * ITEMS_PER_INVOCATION;

    var invocationSum: u32 = 0u;
    for (var itemIndex: u32 = firstItemIndex;
        itemIndex < firstItemIndex + ITEMS_PER_INVOCATION; itemIndex++) {
        if (itemIndex < itemCount) {
            invocationSum += items[itemIndex];
        }
    }

    var itemExclusivePrefixSum: u32 =
        workgroupExclusivePrefixSum(invocationIndex, invocationSum);

    // The last invocation's inclusive prefix sum covers the whole workgroup.
    if (invocationIndex == WORKGROUP_INVOCATIONS - 1u) {
        workgroupAggregates[workgroupId.x] =
            invocationInclusivePrefixSums[invocationIndex];
    }

    for (var itemIndex: u32 = firstItemIndex;
        itemIndex < firstItemIndex + ITEMS_PER_INVOCATION; itemIndex++) {
        if (itemIndex < itemCount) {
            let item: u32 = items[itemIndex];
            items[itemIndex] = itemExclusivePrefixSum;
            itemExclusivePrefixSum += item;
        }
    }
}

// Workgroup's local prefix sums + workgroup's offset = global prefix sums.
@compute @workgroup_size(WORKGROUP_SIZE_X, WORKGROUP_SIZE_Y, 1)
fn addWorkgroupOffsets(@builtin(workgroup_id) workgroupId: vec3<u32>,
    @builtin(local_invocation_index) invocationIndex: u32) {

    let itemCount: u32 = arrayLength(&items);
    let workgroupOffset: u32 = workgroupAggregates[workgroupId.x];
    let firstItemIndex: u32 = workgroupId.x * ITEMS_PER_WORKGROUP +
        invocationIndex * ITEMS_PER_INVOCATION;

    for (var itemIndex: u32 = firstItemIndex;
        itemIndex < firstItemIndex + ITEMS_PER_INVOCATION; itemIndex++) {
        if (itemIndex < itemCount) {
            items[itemIndex] += workgroupOffset;
        }
    }
}
