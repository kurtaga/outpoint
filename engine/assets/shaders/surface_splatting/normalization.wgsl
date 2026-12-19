#include "engine://shaders/common/fullscreen.wgsl"
#include "engine://shaders/common/utils.wgsl"

@group(0) @binding(0) var accumulatedTexture: texture_2d<f32>;

@vertex
fn vertex(@builtin(vertex_index) id: u32) -> @builtin(position) vec4f {
    return fullscreen_vertex_position(id);
}

@fragment
fn fragment(@builtin(position) position: vec4f) -> @location(0) vec4f {
    let pixel: vec2i = vec2i(position.xy);
    let accumulated: vec4f = textureLoad(accumulatedTexture, pixel, 0);

    if (accumulated.a <= 0.0) {
        discard; // no point covered this pixel
    }

    // Summed color divided by summed weight.
    // After all the blending: COLOR_0 is linear (glTF), the target isn't sRGB.
    return vec4f(linear_to_srgb(accumulated.rgb / accumulated.a), 1.0);
}