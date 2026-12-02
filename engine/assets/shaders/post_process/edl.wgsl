#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/utils.wgsl"
#include "engine://shaders/common/fullscreen.wgsl"

struct EdlParameters {
	strength: f32,
	radiusPixels: f32,
	_pad0: vec2f,
}

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> parameters: EdlParameters;
@group(0) @binding(2) var depthTexture: texture_depth_2d;

const NEIGHBOURS = array<vec2i, 8>(
	vec2i(-1,  0),
	vec2i( 1,  0),
	vec2i( 0, -1),
	vec2i( 0,  1),
	vec2i(-1, -1),
	vec2i( 1, -1),
	vec2i(-1,  1),
	vec2i( 1,  1),
);

@vertex
fn vertex(@builtin(vertex_index) id: u32) -> @builtin(position) vec4f {
	return fullscreen_vertex_position(id);
}

@fragment
fn fragment(@builtin(position) position: vec4f) -> @location(0) vec4f {
	let texel = vec2i(position.xy);
	let lastTexel = vec2i(textureDimensions(depthTexture)) - vec2i(1);

	let reciprocalDepth = textureLoad(depthTexture, texel, 0);
	if (reciprocalDepth <= 0.0) {
		return vec4f(1.0);
	}
    let linearDepth = linearize_reversed_z_depth(reciprocalDepth,
        view.nearPlane);
	let log2Depth = log2(linearDepth);

	let radius = i32(max(1.0, parameters.radiusPixels));

	var response = 0.0;
	for (var i = 0u; i < 8u; i = i + 1u) {
		// Clamp to the edge so off-screen neighbours don't darken borders.
		let neighbourTexel = clamp(texel + NEIGHBOURS[i] * radius,
			vec2i(0), lastTexel);
		let neighbourReciprocalDepth = textureLoad(depthTexture,
		    neighbourTexel, 0);

		if (neighbourReciprocalDepth <= 0.0) {
			continue;
		}

        let neigbourLinearDepth = linearize_reversed_z_depth(
            neighbourReciprocalDepth, view.nearPlane);
		let neighbourLog2Depth = log2(neigbourLinearDepth);

		response += max(0.0, log2Depth - neighbourLog2Depth);
	}
	response /= 8.0;

	let shade = exp(-response * parameters.strength);

	return vec4f(shade, shade, shade, 1.0);
}