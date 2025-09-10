struct CameraUniform {
    view: mat4x4f,
    proj: mat4x4f,
    viewProjection: mat4x4f,
    viewport: vec2f, // width, height
    focal: vec2f, // fx, fy
    position: vec3f,
}

@group(0) @binding(0) var<uniform> camera : CameraUniform;


struct VertexInput
{
    @location(0) position: vec3f,
    @location(1) scale: vec3f,
    @location(2) rotation: vec4f,
    @location(3) sh_dc: u32,
    @location(4) opacity: f32,
    @builtin(vertex_index) vertexIndex: u32,
};

struct VertexOutput
{
    @builtin(position) position: vec4f,
    @location(0) offset: vec2f, // interpolated
    @location(1) color: vec4f,
};

fn unpackColor(c: u32) -> vec4f
{
    let r = f32((c      ) & 0xFFu) / 255.0;
    let g = f32((c >>  8) & 0xFFu) / 255.0;
    let b = f32((c >> 16) & 0xFFu) / 255.0;
    let a = f32((c >> 24) & 0xFFu) / 255.0;
    return vec4f(r, g, b, a);
}

const quadCorners = array<vec2f, 6>(
    vec2f(-1.00, -1.00), // Bottom-left
    vec2f(1.00, -1.00), // Bottom-right
    vec2f(-1.00, 1.00), // Top-left

    vec2f(1.00, -1.00), // Bottom-right
    vec2f(1.00, 1.00), // Top-right
    vec2f(-1.00, 1.00)  // Top-left
);


fn createScaleMatrix(scale: vec3f) -> mat4x4f
{
    let scaleMatrix = mat4x4f(
        scale.x, 0, 0, 0,
        0, scale.y, 0, 0,
        0, 0, scale.z, 0,
        0, 0, 0, 1
    );
    return scaleMatrix;
}

fn createRotationMatrix(rotation: vec4f) -> mat4x4f
{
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

fn calculateEigenValues(covarianceMatrix: mat2x2f) -> vec2f
{
    let a = covarianceMatrix[0][0];
    let b = covarianceMatrix[0][1];
    let d = covarianceMatrix[1][1];

    let M = 0.5 * (a + d);
    let m = 0.5 * (a - d);

    let lmbd1 = M + sqrt(m * m + b * b);
    let lmbd2 = M - sqrt(m * m + b * b);

    return vec2f(lmbd1, lmbd2);
}

fn calculateEigenVectors(covarianceMatrix: mat2x2f) -> mat2x2f
{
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

fn createJacobianMatrix(position: vec3f) -> mat4x4f
{
    let u_1 = position.x;
    let u_2 = position.y;
    let u_3 = position.z;

    let j11 = 1 / u_3;
    let j22 = 1 / u_3;
    let j31 = -1 * u_1 / (u_3 * u_3);
    let j32 = -1 * u_2 / (u_3 * u_3);

    var jacobianMatrix = mat4x4(
        j11, 0., j31, 0.,
        0., j22, j32, 0.,
        0., 0., 0., 0.,
        0., 0., 0., 0.,
    );
    jacobianMatrix = transpose(jacobianMatrix);
    return jacobianMatrix;
}

@vertex
fn vs_main(in: VertexInput) -> VertexOutput
{
    var viewPosition = camera.view * vec4f(in.position, 1.0f);
    var clipCenter = camera.proj * viewPosition;
    clipCenter /= clipCenter.w;
    
    let size = 10.0f * 1.5f;

    let rotationMatrix = createRotationMatrix(in.rotation);
    let scaleMatrix = createScaleMatrix(in.scale);

    let jacobianMatrix = createJacobianMatrix(viewPosition.xyz);

    let covMatrix = jacobianMatrix * camera.view * rotationMatrix * scaleMatrix * transpose(scaleMatrix) * transpose(rotationMatrix) * transpose(camera.view) * transpose(jacobianMatrix);
    let cov2DMatrix = mat2x2f(
        covMatrix[0][0], covMatrix[1][0], covMatrix[0][1], covMatrix[1][1]
    );

    let eigenvalues = calculateEigenValues(cov2DMatrix);
    let eigenvectors = calculateEigenVectors(cov2DMatrix);

    let basisVector1 = eigenvectors[0];
    let basisVector2 = eigenvectors[1];

    let offset = (quadCorners[in.vertexIndex].x * basisVector1 + quadCorners[in.vertexIndex].y * basisVector2);

    let clipPosition = clipCenter + vec4f(offset * size, 0.0, 0.0);

    var out : VertexOutput;
    out.position = clipPosition;
    out.offset = quadCorners[in.vertexIndex] * size;
    out.color = unpackColor(in.sh_dc);
    out.color.a *= in.opacity; // override or modulate alpha
    return out;
}

fn gammaEncode(color: vec3f) -> vec3f
{
    return pow(color, vec3f(1.0 / 2.2));
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f
{
    let position = in.offset;

    let r = dot(position, position);

    if (r > 4000.0)
    {                          // outside Gaussian support radius
        discard;                             // throw away fragment
    }
    var e = -0.5 * r;
    let g = exp(e);
	
    let alpha = in.color.a * g;
	
    return vec4f(in.color.rgb, alpha);
    // return vec4f(in.color.rgb, alpha);
}