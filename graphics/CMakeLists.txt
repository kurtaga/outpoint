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

find_package(Dawn CONFIG REQUIRED)
find_package(offset-allocator CONFIG REQUIRED)

target_link_libraries(graphics PUBLIC core dawn::webgpu_dawn
 offset-allocator::offset-allocator)