struct CameraUniform {
    view: mat4x4f,
    proj: mat4x4f,
    viewProjection: mat4x4f,
    inverseViewProjection: mat4x4f,
    viewport: vec2f, // width, height
    focal: vec2f, // fx, fy
    translation: vec3f,
}

@group(0) @binding(0) var<uniform> camera : CameraUniform;

struct VSOut {
    @builtin(position) pos : vec4f,
    @location(0) ndc : vec2f,
};

@vertex
fn vs_main(@builtin(vertex_index) vid : u32) -> VSOut {
    var positions = array<vec2f, 3>(
        vec2f(-1.0, -1.0),
        vec2f( 3.0, -1.0),
        vec2f(-1.0,  3.0)
    );
    var out : VSOut;
    out.pos = vec4f(positions[vid], 0.0, 1.0);
    out.ndc = positions[vid];
    return out;
}
struct FSOut {
    @location(0) color : vec4f,
    @builtin(frag_depth) depth : f32,
};

@fragment
fn fs_main(in: VSOut) -> FSOut {
    var out : FSOut;

    // Reconstruct ray
    let clipNear = vec4f(in.ndc, 0.0, 1.0);
    let clipFar  = vec4f(in.ndc, 1.0, 1.0);

    let worldNear4 = camera.inverseViewProjection * clipNear;
    let worldFar4  = camera.inverseViewProjection * clipFar;

    let worldNear = worldNear4.xyz / worldNear4.w;
    let worldFar  = worldFar4.xyz / worldFar4.w;

    let rayDir = normalize(worldFar - worldNear);

    // Intersect with ground plane y=0
    if (abs(rayDir.y) < 1e-6) {
        discard;
    }
    let t = -worldNear.y / rayDir.y;
    if (t < 0.0) {
        discard;
    }

    let worldPos = worldNear + t * rayDir;

    // Project back to clip space
    let clipPos = camera.viewProjection * vec4f(worldPos, 1.0);
    let ndc = clipPos.xyz / clipPos.w;

// ----- GRID CHECK -----
let spacingFine = 1.0;
let spacingCoarse = 10.0;
let fineThickness = 0.01;
let coarseThickness = 0.04;

// distance to nearest fine/coarse grid line
// distance to nearest fine line (in world units)
let fxFine = abs(worldPos.x - round(worldPos.x / spacingFine) * spacingFine);
let fzFine = abs(worldPos.z - round(worldPos.z / spacingFine) * spacingFine);

// distance to nearest coarse line (in world units)
let fxCoarse = abs(worldPos.x - round(worldPos.x / spacingCoarse) * spacingCoarse);
let fzCoarse = abs(worldPos.z - round(worldPos.z / spacingCoarse) * spacingCoarse);

// fade small grid with distance from camera
let dist = length(worldPos - camera.translation);
let fadeFine = clamp(1.0 - dist / 200.0, 0.0, 1.0); // fades out past ~200 units

var hit = false;
var color = vec3f(0.0);

if (fxCoarse < coarseThickness || fzCoarse < coarseThickness) {
    // coarse grid lines (stronger)
    color = vec3f(0.8, 0.8, 0.8);
    hit = true;
} else if ((fxFine < fineThickness || fzFine < fineThickness) && fadeFine > 0.0) {
    // fine grid lines (lighter, fade with distance)
    color = vec3f(0.6, 0.6, 0.6) * fadeFine;
    hit = true;
}

// Axes override
if (abs(worldPos.x) < coarseThickness) {
    color = vec3f(0.8, 0.4, 0.4); // X axis red
    hit = true;
}
if (abs(worldPos.z) < coarseThickness) {
    color = vec3f(0.4, 0.4, 0.8); // Z axis blue
    hit = true;
}
// if (abs(worldPos.x) < coarseThickness && abs(worldPos.z) < coarseThickness) {
//    color = vec3f(0.8, 0.8, 0.8); // origin highlight
//    hit = true;
// }

if (hit) {
    out.color = vec4f(color, 1.0);
    out.depth = ndc.z * 0.5 + 0.5;
    return out;
}

discard;
return FSOut(vec4f(0.0, 0.0, 0.0, 1.0), 1.0);
}