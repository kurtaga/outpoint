#include "engine://shaders/surface_splatting/common.wgsl"
#include "engine://shaders/common/point.wgsl"

@group(0) @binding(0) var<uniform> view: View;
@group(0) @binding(1) var<uniform> parameters: SurfaceSplattingParameters;
@group(1) @binding(0) var<storage, read> object: Object;
@group(2) @binding(0) var<storage, read> points: array<Point>;

struct VertexOutput {
    // TODO: understand invariants better.
    // Invariant, the position output/result must match for
    // both depth and attribute pass exactly.
    @builtin(position) @invariant position: vec4f,
    @location(0) corner: vec2f,
}

@vertex
fn vertex(@builtin(vertex_index) vertexIndex: u32) -> VertexOutput {
    let point: Point = points[vertexIndex / QUAD_VERTEX_COUNT];
    let corner: vec2f = QUAD_VERTICES[vertexIndex % QUAD_VERTEX_COUNT];

    var out: VertexOutput;
    out.position = point_clip_position(view, object, parameters,
        point.position, corner);
    out.corner = corner;

    return out;
}

@fragment
fn fragment(in: VertexOutput) {
    discard_outside_disk(in.corner);
}