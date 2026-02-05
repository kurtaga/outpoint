struct VSIn {
    @location(0) pos   : vec3<f32>, // kept only to match your layout
    @location(1) color : u32,       // kept only to match your layout
};

struct VSOut {
    @builtin(position) clip : vec4<f32>,
    @location(0) color : vec4<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid : u32, in : VSIn) -> VSOut {
    // classic fullscreen-ish tri
    let tri = array<vec2<f32>, 3>(
    vec2<f32>(in.pos.x - 0.1f, in.pos.y),
    vec2<f32>(in.pos.x, in.pos.y + 0.2f),
    vec2<f32>(in.pos.x  + 0.1f, in.pos.y)
    );

    var out : VSOut;
    out.clip  = vec4<f32>(tri[vid], 0.0, 1.0);
    out.color = unpack4x8unorm(in.color); 
    return out;
}

@fragment
fn fs_main(in : VSOut) -> @location(0) vec4<f32> {
    return in.color;
}