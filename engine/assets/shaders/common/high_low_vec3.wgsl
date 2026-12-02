struct HighLowVec3 {
    whole: vec3i,
    fraction: vec3f
};

fn high_low_vec3_subtract(a: HighLowVec3, b: HighLowVec3) -> vec3f {
    return vec3f(a.whole - b.whole) + (a.fraction - b.fraction);
}
