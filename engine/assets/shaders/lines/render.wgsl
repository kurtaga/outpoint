#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/utils.wgsl"

struct LineSettings {
    opacity: f32,
    // NOTE: separate floats, not a vec3f.
    // A vec3f aligns to 16, so it would start at offset 16.
    _pad0: f32,
    _pad1: f32,
    _pad2: f32,
}

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> settings: LineSettings;

struct VertexInput {
    @builtin(vertex_index) vertexIndex: u32,
    @location(0) startHigh: vec3f,
    @location(1) startLow: vec3f,
    @location(2) endHigh: vec3f,
    @location(3) endLow: vec3f,
    @location(4) packedColor: u32,
    @location(5) width: f32,
}

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
}

// x: 0 picks the start endpoint, 1 the end. y: which side of the line to
// offset towards. Two triangles, same winding as quad_vertex().
fn segment_vertex(vertexIndex: u32) -> vec2f {
    const SEGMENT_VERTICES = array<vec2f, 6>(
        vec2f(0.0, -1.0),
        vec2f(1.0, -1.0),
        vec2f(0.0,  1.0),
        vec2f(1.0, -1.0),
        vec2f(1.0,  1.0),
        vec2f(0.0,  1.0),
    );
    return SEGMENT_VERTICES[vertexIndex % 6];
}

// A segment enclosing the camera has endpoints behind it, where w <= 0 and the
// perspective divide mirrors the point to the far side of the screen. Slide
// such an endpoint along the segment until it sits just in front of the eye.
// Bounding boxes big enough to contain the camera hit this every frame.
fn clip_to_near(endpoint: vec4f, other: vec4f) -> vec4f {
    const MIN_W = 1.0e-6;

    if (endpoint.w >= MIN_W) {
        return endpoint;
    }

    // Both behind the camera: nothing to draw, collapse the segment.
    if (other.w < MIN_W) {
        return vec4f(0.0, 0.0, 0.0, 0.0);
    }

    return mix(endpoint, other, (MIN_W - endpoint.w) / (other.w - endpoint.w));
}

fn to_clip(cameraRelative: vec3f) -> vec4f {
    return view.viewToClip *
        (view.worldToViewLinear * vec4f(cameraRelative, 1.0));
}

@vertex
fn vertex(in: VertexInput) -> VertexOutput {
    let start = relative_translation(in.startHigh, in.startLow,
        view.translationHigh, view.translationLow);
    let end = relative_translation(in.endHigh, in.endLow,
        view.translationHigh, view.translationLow);

    let rawStartClip = to_clip(start);
    let rawEndClip = to_clip(end);

    let startClip = clip_to_near(rawStartClip, rawEndClip);
    let endClip = clip_to_near(rawEndClip, rawStartClip);

    var out: VertexOutput;
    out.color = unpack4x8unorm(in.packedColor);
    out.color.a *= settings.opacity;

    if (startClip.w <= 0.0 || endClip.w <= 0.0) {
        out.position = vec4f(0.0);
        return out;
    }

    // Widen in pixels, not metres, so the line keeps a constant thickness at
    // any distance. WebGPU has no lineWidth, so the segment becomes a quad.
    let halfViewport = 0.5 * vec2f(f32(view.width), f32(view.height));
    let startPixel = (startClip.xy / startClip.w) * halfViewport;
    let endPixel = (endClip.xy / endClip.w) * halfViewport;

    let alongPixel = endPixel - startPixel;
    // Zero-length in screen space (edge viewed head on) has no direction to
    // offset along, so pick an arbitrary one rather than normalizing a zero.
    let direction = select(vec2f(1.0, 0.0), normalize(alongPixel),
        dot(alongPixel, alongPixel) > 0.0);
    let normal = vec2f(-direction.y, direction.x);

    let segmentVertex = segment_vertex(in.vertexIndex);
    let clip = mix(startClip, endClip, segmentVertex.x);

    // Scale by w so the offset survives the perspective divide unchanged.
    let offset = normal * segmentVertex.y *
        (0.5 * in.width) / halfViewport;

    out.position = vec4f(clip.xy + offset * clip.w, clip.z, clip.w);

    return out;
}

@fragment
fn fragment(in: VertexOutput) -> @location(0) vec4f {
    return in.color;
}