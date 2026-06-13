#include "../common/view_uniform.wgsl"

struct EdlUniform {
	strength: f32,
	radiusPixels: f32,
	_pad0: vec2f,
}
@group(0) @binding(0) var depthTexture: texture_depth_2d;
@group(0) @binding(1) var<uniform> edl: EdlUniform;
@group(1) @binding(0) var<uniform> view: ViewUniform;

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

// Convert a [0,1] depth-buffer value to positive eye-space distance.
// Standard finite perspective; for infinite-far / reverse-Z, reconstruct from
// view.inverseProjectionMatrix instead.
fn linearize(rawDepth: f32) -> f32 {
	return view.near * view.far /
		(view.far - rawDepth * (view.far - view.near));
}

// Output is a per-pixel shade factor; the pipeline's multiply blend applies it
// as sceneColor *= shade. We never read the color here (depth-only).
@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
	let coord = vec2i(in.position.xy);
	let maxCoord = vec2i(textureDimensions(depthTexture)) - vec2i(1);

	let centerRaw = textureLoad(depthTexture, coord, 0);

	// Cleared depth = no geometry: factor 1.0 leaves the background untouched.
	if (centerRaw >= 1.0) {
		return vec4f(1.0);
	}

	let centerLog = log2(linearize(centerRaw));
	let radius = i32(max(1.0, edl.radiusPixels));

	var response = 0.0;
	for (var i = 0u; i < 8u; i = i + 1u) {
		// Clamp to the edge so off-screen neighbours don't darken borders.
		let neighbourCoord = clamp(coord + NEIGHBOURS[i] * radius,
			vec2i(0), maxCoord);
		let neighbourRaw = textureLoad(depthTexture, neighbourCoord, 0);

		if (neighbourRaw >= 1.0) {
			continue;
		}

		let neighbourLog = log2(linearize(neighbourRaw));
		response += max(0.0, centerLog - neighbourLog);
	}
	response /= 8.0;

	let shade = exp(-response * edl.strength);

	return vec4f(shade, shade, shade, 1.0);
}
