struct HighLowVec3 {
    high: vec3f,
    low: vec3f
};

fn high_low_vec3_subtract(a: HighLowVec3, b: HighLowVec3) -> vec3f {
    let highDifference = a.high - b.high;
    let lowDifference = a.low - b.low;

    return highDifference + lowDifference;
}