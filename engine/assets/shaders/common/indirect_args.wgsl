struct DrawIndirectArgs {
    vertexCount: u32,
    instanceCount: u32,
    firstVertex: u32,
    firstInstance: u32,
}

struct DispatchIndirectArgs {
    workgroupCountX: u32,
    workgroupCountY: u32,
    workgroupCountZ: u32,
}