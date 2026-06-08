struct Ray
{
    origin: vec3<f32>,
    direction: vec3<f32>, // normalized
}

fn make_ray(origin: vec3<f32>, direction: vec3<f32>) -> Ray
{
    return Ray(origin, normalize(direction));
}

// Deprecated
fn make_camera_ray_deprecated(pixel: vec2<f32>, camera_width: u32, camera_height: u32,
    camera_position: vec3<f32>, camera_forward: vec3<f32>, camera_up: vec3<f32>,
    fov_y: f32) -> Ray
{
    // Aspect ratio from resolution
    let aspect = f32(camera_width) / f32(camera_height);

    // Assume image plane placed at distance d = 1.0 in front of the camera.
    // In camera space the camera looks along -Z, so the plane lies at z = -d.
    // The exact value of d doesn't matter because the ray direction is normalized
    // in make_ray(), but using d = 1.0 keeps the math explicit.
    let d = 1.0;

    // tan(half_fov_y) = half_height / d
    // half_height = d * tan(half_fov_y)
    let half_fov_y = fov_y * 0.5;
    let half_height = d * tan(half_fov_y);

    let half_width  = aspect * half_height;

    // u, v = (0, 0) is bottom-left.
    // u, v = (1, 1) is top-right.
    let u = (pixel.x + 0.5) / f32(camera_width);
    let v = 1.0 - (pixel.y + 0.5) / f32(camera_height);

    // Map u,v from [0,1] to [-1,1] so that the image plane
    // is centered around the camera's forward axis.
    // uu, vv = (-1, -1) is bottom-left.
    // uu, vv = (1, 1) is top-right.
    let uu = u * 2.0 - 1.0;
    let vv = v * 2.0 - 1.0;

    let x = uu * half_width;
    let y = vv * half_height;
    let z = d;

    // Orthonormal camera basis in world space
    let forward = normalize(camera_forward);
    let right = normalize(cross(forward, camera_up));
    // Recompute up to enforce an orthonormal basis.
    // The input camera_up may not be perfectly orthogonal to forward
    // due to floating-point drift.
    // Re-orthonormalizing is cheap.
    let up = cross(right, forward); // normalized

    // Point on the image plane in world space
    let pixel_position = camera_position + right * x + up * y + forward * z;

    let dir = pixel_position - camera_position;

    return make_ray(vec3f(0), dir);
}

// Make a ray from camera through a pixel
// The ray is in camera-relative space
fn make_camera_ray(pixel: vec2<f32>, camera_width: u32, camera_height: u32,
    inverse_view_projection: mat4x4<f32>, camera_position: vec3<f32>) -> Ray
{
    // Pixel coordinates to NDC
    let ndc_x = (pixel.x / f32(camera_width)) * 2.0 - 1.0;
    let ndc_y = 1.0 - (pixel.y / f32(camera_height)) * 2.0;

    let ndc_near = vec4<f32>(ndc_x, ndc_y, 0.0, 1.0);  // near = 0
    let ndc_far  = vec4<f32>(ndc_x, ndc_y, 1.0, 1.0);  // far  = 1

    let world_homo_near = inverse_view_projection * ndc_near;
    let world_homo_far  = inverse_view_projection * ndc_far;

    // Every time you want to interpret a homogeneous coordinate as Euclidean point,
    // you must divide by w
    let world_near = world_homo_near.xyz / world_homo_near.w;
    let world_far  = world_homo_far.xyz / world_homo_far.w;

    let direction = normalize(world_far - world_near);

    return make_ray(vec3f(0), direction);
    // return make_ray(world_near - camera.position, direction);
    // No longer ray is dependent on camera position
    // return make_ray(camera_position, direction);
}

fn make_camera_ray_sibaku(pixel: vec2<f32>, camera_width: u32, camera_height: u32,
    inverse_projection: mat4x4<f32>, inverse_view: mat4x4<f32>) -> Ray
{
    let px = floor(pixel) + vec2f(0.5);

    // pixel -> NDC
    let ndc_x = (px.x / f32(camera_width)) * 2.0 - 1.0;
    let ndc_y = 1.0 - (px.y / f32(camera_height)) * 2.0;

    // NDC direction (ZO depth: z = 0 is near)
    let ndc = vec4f(ndc_x, ndc_y, 0.0, 1.0);

    // inverse projection -> view-space direction
    var dir_view = inverse_projection * ndc;
    dir_view.w = 0.0; // THIS IS THE KEY

    // view -> world
    let dir_world = (inverse_view * dir_view).xyz;

    return make_ray(vec3f(0.0), dir_world);
}


fn ray_point(ray: Ray, t: f32) -> vec3<f32>
{
    return ray.origin + t * ray.direction;
}

