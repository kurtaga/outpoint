#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/utils.wgsl"

struct Edl {
	strength: f32,
	radiusPixels: f32,
	_pad0: vec2f,
}

@group(0) @binding(0) var depthTexture: texture_depth_2d;
@group(0) @binding(1) var<uniform> edl: Edl;
@group(1) @binding(0) var<uniform> view: View;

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

struct VertexOutput {
	@builtin(position) position: vec4f,
}

@vertex
fn vertex(@builtin(vertex_index) id: u32) -> VertexOutput {
	// Fullscreen triangle.
	let uv = vec2f(f32((id << 1u) & 2u), f32(id & 2u));

	var out: VertexOutput;
	out.position = vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
	return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
	let coord = vec2i(in.position.xy);
	let maxCoord = vec2i(textureDimensions(depthTexture)) - vec2i(1);

	let reciprocalDepth = textureLoad(depthTexture, coord, 0);
	if (reciprocalDepth <= 0.0) {
		return vec4f(1.0);
	}
    let linearDepth = linearize_reversed_z_depth(reciprocalDepth,
        view.nearPlane);
	let log2Depth = log2(linearDepth);

	let radius = i32(max(1.0, edl.radiusPixels));

	var response = 0.0;
	for (var i = 0u; i < 8u; i = i + 1u) {
		// Clamp to the edge so off-screen neighbours don't darken borders.
		let neighbourCoord = clamp(coord + NEIGHBOURS[i] * radius,
			vec2i(0), maxCoord);
		let neighbourReciprocalDepth = textureLoad(depthTexture,
		    neighbourCoord, 0);

		if (neighbourReciprocalDepth <= 0.0) {
			continue;
		}

        let neigbourLinearDepth = linearize_reversed_z_depth(
            neighbourReciprocalDepth, view.nearPlane);
		let neighbourLog2Depth = log2(neigbourLinearDepth);

		response += max(0.0, log2Depth - neighbourLog2Depth);
	}
	response /= 8.0;

	let shade = exp(-response * edl.strength);

	return vec4f(shade, shade, shade, 1.0);
}