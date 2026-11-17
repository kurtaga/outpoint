#include "engine://shaders/common/view.wgsl"
#include "engine://shaders/common/object.wgsl"
#include "engine://shaders/common/utils.wgsl"

fn quad_vertex(vertexIndex: u32) -> vec2f {
    const QUAD_VERTICES = array<vec2f, 6>(
        vec2f(-1.0, -1.0),
        vec2f( 1.0, -1.0),
        vec2f(-1.0,  1.0),
        vec2f( 1.0, -1.0),
        vec2f( 1.0,  1.0),
        vec2f(-1.0,  1.0),
    );
    return QUAD_VERTICES[vertexIndex % 6];
}

struct KernelVertex {
    clipPosition: vec4f,
    // Point center in view space and the kernel's world-space radius,
    // needed by the paraboloid depth in the fragment shader.
    centerView: vec3f,
    radius: f32,
}

fn kernel_vertex_position(view: View, object: Object, localPosition: vec3f,
    quadVertex: vec2f, kernelSize: f32,
    kernelDistanceSizeGrowth: f32) -> vec4f {
    return kernel_vertex(view, object, localPosition, quadVertex, kernelSize,
        kernelDistanceSizeGrowth).clipPosition;
}

fn kernel_vertex(view: View, object: Object, localPosition: vec3f,
    quadVertex: vec2f, kernelSize: f32,
    kernelDistanceSizeGrowth: f32) -> KernelVertex {
    // Položaj točke glede na kamero
    let centerPosition =
        (object.localToWorldLinear * vec4f(localPosition, 1.0)).xyz +
        high_low_vec3_subtract(object.translation, view.translation);

    // Transformacija v koordinatni sistem kamere
    let centerView = view.worldToViewLinear *
        vec4f(centerPosition, 1.0);

    // Velikost kvadrata
    let distanceToEye = length(centerView.xyz);
    let radius = max(
        kernelSize,
        distanceToEye * kernelDistanceSizeGrowth
    );

    // Konstrukcija kvadrata v koordinatnem sistemu kamere
    let vertexView = vec4f(
        centerView.xy + quadVertex * radius,
        centerView.z,
        1.0
    );

    // Projekcija oglišča
    return KernelVertex(view.viewToClip * vertexView, centerView.xyz, radius);
}

// Potree's paraboloid: the center keeps the point's depth and the rest
// is pushed away from the camera by radius * (u^2 + v^2).
fn kernel_paraboloid_depth(view: View, centerView: vec3f, radius: f32,
    quadVertex: vec2f) -> f32 {
    // View space looks down -Z, so subtracting moves away from the camera.
    let viewPosition = vec4f(centerView.xy + quadVertex * radius,
        centerView.z - dot(quadVertex, quadVertex) * radius, 1.0);
    let clip = view.viewToClip * viewPosition;
    return clip.z / clip.w;
}

fn kernel_discard(quadVertex: vec2f) {
#if defined KERNEL_SQUARE
    // NOTE: explicitly define, for clarity purposes.
    // Nothing to discard.
#elif defined KERNEL_DISK
    if (dot(quadVertex, quadVertex) > 1.0) {
        discard;
    }
#elif defined KERNEL_PARABOLOID
    // Unlike Potree, paraboloids are clipped to a circle too, so the
    // square corners don't show at silhouettes and sparse areas.
    if (dot(quadVertex, quadVertex) > 1.0) {
        discard;
    }
#else
#error "Point kernel shape not defined"
#endif
}

fn kernel_weight(quadVertex: vec2f, falloff: f32) -> f32 {
    return exp(-falloff * dot(quadVertex, quadVertex));
}