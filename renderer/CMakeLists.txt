 add_library(renderer STATIC
     src/WgpuInstance.cpp
     src/Surface.cpp
     src/Device.cpp
     src/ShaderSource.cpp
     src/ShaderModuleCache.cpp
     src/PipelineCache.cpp
#     src/BufferAllocation.cpp
#     src/BufferAllocator.cpp
#     src/detail/BufferArena.cpp
#     src/detail/BufferPage.cpp
#     src/detail/BufferPool.cpp
 )

 target_include_directories(renderer PUBLIC include)

 # Explicitly also list core (even though it would propagate through math).
 # Don't rely on transitive propagation just because it "happens to work".
 target_link_libraries(renderer PUBLIC core math dawn::webgpu_dawn)
