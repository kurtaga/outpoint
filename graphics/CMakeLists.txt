 add_library(graphics STATIC
     src/WgpuInstance.cpp
     src/Surface.cpp
     src/Device.cpp
 src/Wgsl.cpp
     src/PipelineCache.cpp
     src/CommandEncoder.cpp
     src/GpuProfiler.cpp
 #     src/BufferAllocation.cpp
#     src/BufferAllocator.cpp
#     src/detail/BufferArena.cpp
#     src/detail/BufferPage.cpp
#     src/detail/BufferPool.cpp
 )

 target_include_directories(graphics PUBLIC include)

 # Explicitly also list core (even though it would propagate through math).
 # Don't rely on transitive propagation just because it "happens to work".
 target_link_libraries(graphics PUBLIC core math dawn::webgpu_dawn)
