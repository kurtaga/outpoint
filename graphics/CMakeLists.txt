add_library(graphics STATIC
    src/WgpuInstance.cpp
    src/Surface.cpp
    src/Device.cpp
    src/ShaderSourcePreprocessor.cpp
    src/PipelineCache.cpp
    src/CommandEncoder.cpp
    src/GpuProfiler.cpp
    src/detail/TracyWgpu.cpp
    src/TextureCache.cpp
)

target_include_directories(graphics PUBLIC include)

find_package(offset-allocator CONFIG REQUIRED)

# Explicitly also list core (even though it would propagate through math).
# Don't rely on transitive propagation just because it "happens to work".
target_link_libraries(graphics PUBLIC core math dawn::webgpu_dawn
 offset-allocator::offset-allocator)