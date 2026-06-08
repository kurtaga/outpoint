#include "../common/view_uniforms.wgsl"

struct Gaussian {
    position: vec3f,
    _pad0: f32,
    scale: vec3f,
    _pad1: f32,
    rotation: vec4f,
    sh_dc: u32,
    opacity: f32,
    _pad2: f32,
    _pad3: f32,
};

struct PerGaussianSplat {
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

fn createJacobianMatrix(p: vec3f) -> mat4x4f {
    let A = view.projectionMatrix[0][0];
    let F = view.projectionMatrix[1][1];
    let L = view.projectionMatrix[3][2];
    let z2 = p.z * p.z;

    var jacobianMatrix = mat4x4(
        -A / p.z, 0., A * p.x / z2, 0.,
        0., -F / p.z, F * p.y / z2, 0.,
        0., 0., L / z2, 0.,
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

@group(0) @binding(0) var<uniform> view: PerView;

@group(1) @binding(0) var<storage, read> gaussians: array<Gaussian>;
@group(1) @binding(1) var<storage, read> indices: array<u32>;

@group(2) @binding(0) var<uniform> transform: PerGaussianSplat;

@vertex
fn vs_main(
    @builtin(vertex_index) vertexIndex: u32,
    @builtin(instance_index) instanceIndex: u32
) -> VertexOutput {
    let sortedIndex = indices[instanceIndex];   // indirection
    let vertexInQuad = vertexIndex;  // 0-5 for quad corners
    let gaussian = &gaussians[sortedIndex];

    var viewPosition = view.viewMatrix * transform.matrixWorld * vec4f((*gaussian).position, 1);

    var clipCenter = view.projectionMatrix * viewPosition;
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
    let V = view.viewMatrix;
    let J = createJacobianMatrix(viewPosition.xyz);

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
