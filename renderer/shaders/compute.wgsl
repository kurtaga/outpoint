// Match your C++ struct `core::Point` layout
struct Point {
    position : vec3<f32>,
    color    : u32,
};

@group(0) @binding(0)
var<storage, read_write> points : array<Point>;

// A tiny movement delta (tweak as needed)
const DELTA : f32 = 0.001;

@compute @workgroup_size(64)
fn cs_main(@builtin(global_invocation_id) global_id : vec3<u32>) {
    let i = global_id.x;

    // Guard against out-of-bounds access
    if (i >= arrayLength(&points)) {
        return;
    }

    // Move the point slowly to the right
    points[i].position.x += DELTA;
}