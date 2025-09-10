struct Params {
  n: u32,   // number of valid items
  k: u32,   // outer-loop bitonic length (2,4,8,...)
  j: u32,   // inner partner distance (k/2,k/4,...,1)
  dir: u32, // 1 = ascending, 0 = descending
};

@group(0) @binding(0) var<storage, read> values : array<f32>;
@group(0) @binding(1) var<storage, read_write> indices : array<u32>;   // permutation
@group(1) @binding(0) var<uniform> params : Params;

@compute @workgroup_size(256)
fn cs_main(@builtin(global_invocation_id) gid: vec3u) {
  let i = gid.x;
  if (i >= params.n) { return; }

  let j   = params.j;
  let k   = params.k;
  let ixj = i ^ j;

  // one thread per pair + OOB guard
  if (ixj <= i || ixj >= params.n) { return; }

  // classic bitonic direction for this i,k stage
  let up = (i & k) == 0u;

  // optionally flip overall direction
  let wantAsc   = params.dir == 1u;
  let ascending = (up == wantAsc);

  // load pair
  let idxA = indices[i];
  let idxB = indices[ixj];
  let a = values[idxA];
  let b = values[idxB];

  // swap if (a > b) == ascending
  if ((a > b) == ascending) {
    indices[i]  = idxB;
    indices[ixj] = idxA;
  }
}
