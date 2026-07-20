struct PointCloudSettings {
    kernelSize: f32,
    kernelDistanceSizeGrowth: f32,

    // For surface interpolation.
    interpolationDepthThreshold: f32,
    interpolationFalloff: f32,
}