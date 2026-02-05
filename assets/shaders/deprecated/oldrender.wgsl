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


fn createScaleMatrix(scale: vec3f) -> mat3x3f
{
    let scaleMatrix = mat3x3f(
        scale.x, 0, 0,
        0, scale.y, 0,
        0, 0, scale.z
    );
    return scaleMatrix;
}

fn createRotationMatrix(rotation: vec4f) -> mat3x3f
{
    let w = rotation.x;
    let x = rotation.y;
    let y = rotation.z;
    let z = rotation.w;

    let rotationMatrix = mat3x3f(
        1 - 2 * (y * y + z * z),
        2 * (x * y + w * z),
        2 * (x * z - w * y),

        2 * (x * y - w * z),
        1 - 2 * (x * x + z * z),
        2 * (y * z + w * x),

        2 * (x * z + w * y),
        2 * (y * z - w * x),
        1 - 2 * (x * x + y * y),
    );
    return rotationMatrix;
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

fn createJacobianMatrix(position: vec3f) -> mat3x3f
{
    let z = max(position.z, 1e-4);

    let u_1 = position.x;
    let u_2 = position.y;
    let u_3 = position.z;

    let j11 = 1 / u_3;
    let j22 = 1 / u_3;
    let j31 = -1 * u_1 / (u_3 * u_3);
    let j32 = -1 * u_2 / (u_3 * u_3);

    var jacobianMatrix = mat3x3f(
        j11, 0., 0.,
        0., j22, 0.,
        j31, j32, 0.
    );

    return jacobianMatrix;
}

@vertex
fn vs_main(in: VertexInput) -> VertexOutput
{
    let size = 1.0f;

    var viewPosition = camera.view * vec4f(in.position, 1.0f);
    var screenPosition = camera.proj * viewPosition;
    var screenPosition2D = screenPosition.xy / screenPosition.w;
    
    let R = createRotationMatrix(in.rotation);
    let S = createScaleMatrix(in.scale);
    let V = mat3x3f(camera.view[0].xyz, camera.view[1].xyz, camera.view[2].xyz);
    let J = createJacobianMatrix(viewPosition.xyz);

    // let C = J * V * R * S * transpose(S) * transpose(R) * transpose(V) * transpose(J);
    //let C2D = mat2x2f(
    //    C[0][0], C[1][0], C[0][1], C[1][1]
    //);

    //let eigenvalues = calculateEigenValues(C2D);
    //let eigenvectors = calculateEigenVectors(C2D);

    //let V1 = eigenvectors[0];
    //let V2 = eigenvectors[1];

    //let offset = (quadCorners[in.vertexIndex].x * V1 + quadCorners[in.vertexIndex].y * V2);
 
    //let clipPosition = vec4f(screenPosition2D + offset.xy, 0, 1);

    let T = J * V * R * S;
    let C = T * transpose(T);

    let a = C[0][0];
    let b = C[0][1];
    let d = C[1][1];

    let M = (a + d) / 2;
    let m = (a - d) / 2;
    let r = length(vec2f(m, b));
    let L1 = M + r;
    let L2 = M - r;

    let V1 = normalize(vec2f(b, L1 - a)) * sqrt(L1);
    let V2 = normalize(vec2f(a - L1, b)) * sqrt(L2);

    let x = quadCorners[in.vertexIndex].x * V1;
    let y = quadCorners[in.vertexIndex].y * V2;

    let clipPosition = vec4f(screenPosition2D + x + y, 0, 1);

    var out : VertexOutput;
    out.position = clipPosition;
    out.offset = quadCorners[in.vertexIndex] * size;
    out.color = unpackColor(in.sh_dc);
    //out.color.a = in.opacity; // override or modulate alpha !!!!!
    return out;
}

fn gammaEncode(color: vec3f) -> vec3f
{
    return pow(color, vec3f(1.0 / 2.2));
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f
{
    let r2 = dot(in.offset, in.offset);
    if (r2 > 1.0) {
        discard;
    }
    let g = exp(-0.5 * r2);
    let alpha = in.color.a * g;
    return vec4f(in.color.rgb * alpha, alpha);
}