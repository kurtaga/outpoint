struct CameraUniform {
    view: mat4x4f,
    proj: mat4x4f,
    viewProjection: mat4x4f,
    inverseViewProjection: mat4x4f,
    viewport: vec2f, // width, height
    focal: vec2f, // fx, fy
    translation: vec3f,
}

struct Transform {
    matrixWorld: mat4x4f,
}

@group(0) @binding(0) var<uniform> camera : CameraUniform;
@group(1) @binding(0) var<storage, read> transform : Transform;

struct VertexInput
{
    @location(0) position: vec3f,
    @location(1) color: u32,
    @builtin(vertex_index) vertexIndex: u32,
}

struct VertexOutput
{
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
};

// One centimeter quad
const quadCorners = array<vec2f, 6>(
    vec2f(-0.005, -0.005), // Bottom-left
    vec2f( 0.005, -0.005), // Bottom-right
    vec2f(-0.005,  0.005), // Top-left

    vec2f( 0.005, -0.005), // Bottom-right
    vec2f( 0.005,  0.005), // Top-right
    vec2f(-0.005,  0.005)  // Top-left
);

fn unpackColor(c: u32) -> vec4f {
    let r = f32((c      ) & 0xFFu) / 255.0;
    let g = f32((c >>  8) & 0xFFu) / 255.0;
    let b = f32((c >> 16) & 0xFFu) / 255.0;
    let a = f32((c >> 24) & 0xFFu) / 255.0;
    return vec4f(r, g, b, a);
}

@vertex
fn vs_main(in: VertexInput) -> VertexOutput
{
    let pointSize = 60.0f;

    var out : VertexOutput;
    
    // World transform
    let worldPosition = (transform.matrixWorld * vec4f(in.position, 1.0)).xyz;

    // World space up
    let worldUp = vec3f(0.0, 1.0, 0.0); // We assume the camera doesn't roll thus the worldUp is always the same

    // Direction from the point to the camera in world space 
    let pointToCamera = normalize(camera.translation - worldPosition);

    // Right vector is perpendicular to pointToCamera and global worldUp
    let right = normalize(cross(pointToCamera, worldUp));

    // Now calculate the actual up vector, which is perpendicular to both pointToCamera and right
    let up = cross(right, pointToCamera); // No need to normalize, both already are

    // Calculate instance offset in world space
    var offset = right * quadCorners[in.vertexIndex].x + up * quadCorners[in.vertexIndex].y;
    offset = offset * pointSize; // Point size is given in cm

    // Calculate the world position of the instance
    let finalPosition = worldPosition + offset;

    // Transform to clip space
    out.position = camera.viewProjection * vec4f(finalPosition, 1.0);
    //out.position = vec4f(out.position.x, out.position.y, out.position.z, 1.0);

    out.color = unpackColor(in.color); 

    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f
{
    return in.color; 
}