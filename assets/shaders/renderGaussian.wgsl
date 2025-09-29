struct CameraUniform {
    view: mat4x4f,
    proj: mat4x4f,
    viewProjection: mat4x4f,
    inverseViewProjection: mat4x4f,
    viewport: vec2f, // width, height
    focal: vec2f, // fx, fy
    translation: vec3f,
}

struct Gaussian {
    position: vec3f,
    scale: vec3f,
    rotation: vec4f,
    sh_dc: u32,
    opacity: f32,
};

struct Transform {
    matrixWorld: mat4x4f,
}

struct VertexOutput {
    @builtin(position) clipPosition: vec4f,
    @location(0) @interpolate(flat) color: vec4f,
    @location(1) @interpolate(linear) offset: vec2f,
    @location(2) @interpolate(flat) scale: f32,
}

fn unpackColor(c: u32) -> vec4f
{
    let r = f32((c      ) & 0xFFu) / 255.0;
    let g = f32((c >>  8) & 0xFFu) / 255.0;
    let b = f32((c >> 16) & 0xFFu) / 255.0;
    let a = f32((c >> 24) & 0xFFu) / 255.0;
    return vec4f(r, g, b, a);
}

fn createScaleMatrix(scale: vec3f) -> mat4x4f {
    let scaleMatrix = mat4x4f(
        scale.x, 0, 0, 0,
        0, scale.y, 0, 0,
        0, 0, scale.z, 0,
        0, 0, 0, 1
    );
    return scaleMatrix;
}

fn createRotationMatrix(rotation: vec4f) -> mat4x4f {
    let q_x = rotation.y;
    let q_y = rotation.z;
    let q_z = rotation.w;
    let q_w = rotation.x;

    let r11 = 1 - 2 * (q_y * q_y + q_z * q_z);
    let r12 = 2 * (q_x * q_y + q_w * q_z);
    let r13 = 2 * (q_x * q_z - q_w * q_y);
    let r21 = 2 * (q_x * q_y - q_w * q_z);
    let r22 = 1 - 2 * (q_x * q_x + q_z * q_z);
    let r23 = 2 * (q_w * q_x + q_y * q_z);
    let r31 = 2 * (q_w * q_y + q_x * q_z);
    let r32 = 2 * (q_y * q_z - q_w * q_x);
    let r33 = 1 - 2 * (q_x * q_x + q_y * q_y);

    let rotationMatrix = mat4x4f(
        r11, r21, r31, 0,
        r12, r22, r32, 0,
        r13, r23, r33, 0,
        0, 0, 0, 0
    );
    return transpose(rotationMatrix);
}

fn calculateEigenValues(covarianceMatrix: mat2x2f) -> vec2f {
    let a = covarianceMatrix[0][0];
    let b = covarianceMatrix[0][1];
    let d = covarianceMatrix[1][1];

    let M = 0.5 * (a + d);
    let m = 0.5 * (a - d);

    let lmbd1 = M + sqrt(m * m + b * b);
    let lmbd2 = M - sqrt(m * m + b * b);

    return vec2f(lmbd1, lmbd2);
}

fn calculateEigenVectors(covarianceMatrix: mat2x2f) -> mat2x2f {
    let a = covarianceMatrix[0][0];
    let b = covarianceMatrix[0][1];
    let d = covarianceMatrix[1][1];

    let lmbds = calculateEigenValues(covarianceMatrix);
    let lmbd1 = lmbds.x;
    let lmbd2 = lmbds.y;

    var eigenvectors: mat2x2<f32>;

    eigenvectors[0] = normalize(vec2f(b, lmbd1 - a)) * sqrt(lmbd1);
    eigenvectors[1] = normalize(vec2f(eigenvectors[0].y, - eigenvectors[0].x)) * sqrt(lmbd2);

    return eigenvectors;
}

fn createJacobianMatrix(position: vec3f, focal: vec2f) -> mat4x4f {
    let u_1 = position.x;
    let u_2 = position.y;
    let u_3 = position.z;

    let j11 = focal.x / u_3;
    let j22 = focal.y / u_3;
    let j31 = -focal.x * u_1 / (u_3 * u_3);
    let j32 = -focal.y * u_2 / (u_3 * u_3);

    var jacobianMatrix = mat4x4(
        j11, 0., j31, 0.,
        0., j22, j32, 0.,
        0., 0., 0., 0.,
        0., 0., 0., 0.,
    );
    jacobianMatrix = transpose(jacobianMatrix);
    return jacobianMatrix;
}

const quadCorners = array<vec2f, 6>(
    vec2f(-1, -1),  // Bottom-left
    vec2f( 1, -1),  // Bottom-right
    vec2f(-1,  1),  // Top-left
    vec2f( 1, -1),  // Bottom-right
    vec2f( 1,  1),  // Top-right
    vec2f(-1,  1)   // Top-left
);

@group(0) @binding(0) var<uniform> camera : CameraUniform;

@group(1) @binding(0) var<storage, read>  gaussians  : array<Gaussian>;
@group(1) @binding(1) var<storage, read> indices   : array<u32>;

@group(2) @binding(0) var<storage, read> transform : Transform;

@vertex
fn vs_main(@builtin(vertex_index) index: u32) -> VertexOutput {
    let logicalIndex  = index / 6;
    let vertexInQuad  = index % 6;
    let sortedIndex   = indices[logicalIndex];   // indirection
    let gaussian      = &gaussians[sortedIndex];

    var viewPosition = camera.view * transform.matrixWorld * vec4f((*gaussian).position, 1);

    var clipCenter = camera.proj * viewPosition;
    clipCenter /= clipCenter.w;

    let size = 15.0 * 1.5;

let R_world = mat4x4f(
    vec4f(transform.matrixWorld[0].xyz, 0.0),
    vec4f(transform.matrixWorld[1].xyz, 0.0),
    vec4f(transform.matrixWorld[2].xyz, 0.0),
    vec4f(0.0, 0.0, 0.0, 1.0)
);
    let R = createRotationMatrix(normalize((*gaussian).rotation));
    let S = createScaleMatrix((*gaussian).scale);
    let V = camera.view;
    let J = createJacobianMatrix(viewPosition.xyz, camera.focal);

    let covMatrix = J * V * R_world * R * S * transpose(S) * transpose(R) * transpose(R_world) * transpose(V) * transpose(J);
    let cov2DMatrix = mat2x2f(
        covMatrix[0][0], covMatrix[1][0], covMatrix[0][1], covMatrix[1][1]
    );


    let eigenvalues = calculateEigenValues(cov2DMatrix);
    let eigenvectors = calculateEigenVectors(cov2DMatrix);

    let maxLambda = 20.0; // clamp in pixels
let l1 = min(eigenvalues.x, maxLambda);
let l2 = min(eigenvalues.y, maxLambda);

// scale basis vectors with clamped eigenvalues
let basisVector1 = normalize(eigenvectors[0]) * sqrt(l1);
let basisVector2 = normalize(eigenvectors[1]) * sqrt(l2);

    let offset = (quadCorners[vertexInQuad].x * basisVector1 + quadCorners[vertexInQuad].y * basisVector2);

    let clipPosition = clipCenter + vec4f(offset * size, 0.0, 0.0);

    var output: VertexOutput;
    output.clipPosition = clipPosition;
    output.color = unpackColor((*gaussian).sh_dc);
    output.offset = quadCorners[vertexInQuad] * size;
    output.scale = 1.0f;
    return output;
}

@fragment
fn fs_main(input: VertexOutput) -> @location(0) vec4f {

    // return vec4f(input.color.rgb * 1., 1.);

    let position = input.offset;

    let r = dot(position, position);
    var e = -0.5 * r;
    let g = exp(e);

    let alpha = input.color.a * g;

    return vec4f(input.color.rgb, alpha);
}
