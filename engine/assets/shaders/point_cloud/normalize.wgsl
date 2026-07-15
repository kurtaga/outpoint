#include "engine://shaders/common/fullscreen.wgsl"

@group(0) @binding(0) var accumulatedTexture: texture_2d<f32>;

@vertex
fn vertex(@builtin(vertex_index) id: u32) -> @builtin(position) vec4f {
    return fullscreen_vertex_position(id);
}

@fragment
fn fragment(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let coord = vec2i(position.xy);
    let accumulated = textureLoad(accumulatedTexture, coord, 0);

    // No point covered this pixel (summed weight 0) — leave the background.
    if (accumulated.a <= 0.0) {
        discard;
    }

    // Weighted average colour: summed colour divided by summed weight.
    return vec4f(accumulated.rgb / accumulated.a, 1.0);
}
