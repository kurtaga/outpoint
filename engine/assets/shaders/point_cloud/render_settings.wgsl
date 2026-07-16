struct PointCloudRenderSettings {
    kernelSize: f32,
    kernelDistanceSizeGrowth: f32,

    // For surface interpolation.
    depthThreshold: f32,
    falloff: f32,
}