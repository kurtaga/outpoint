// One oversized triangle covering clip space [-1, 1].
fn fullscreen_vertex_position(vertexIndex: u32) -> vec4f {
    const TRIANGLE_VERTICES: array<vec2f, 3> = array(
        vec2f(-1.0, -1.0),
        vec2f( 3.0, -1.0),
        vec2f(-1.0,  3.0),
    );

    return vec4f(TRIANGLE_VERTICES[vertexIndex], 0.0, 1.0);
}