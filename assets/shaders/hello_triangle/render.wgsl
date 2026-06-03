struct ColorUniform {
    color: vec4f,
}

@group(0) @binding(0) var<uniform> colorUniform: ColorUniform;

@vertex
fn vertex(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
    var positions = array<vec2f, 3>(
        vec2f(-0.5, -0.5),
        vec2f( 0.5, -0.5),
        vec2f( 0.0,  0.5));

    return vec4f(positions[index], 0.0, 1.0);
}

@fragment
fn fragment() -> @location(0) vec4f {
    return colorUniform.color;
}
