add_library(renderer STATIC
	src/BindGroup.cpp
	src/BindGroupLayout.cpp
	src/Buffer.cpp
	src/BufferAllocation.cpp
	src/BufferAllocator.cpp
	src/ComputePipeline.cpp
	src/Device.cpp
	src/PipelineLayout.cpp
	src/RenderGraph.cpp
	src/RenderPipeline.cpp
	src/Sampler.cpp
	src/ShaderModule.cpp
	src/Surface.cpp
	src/Texture.cpp
	src/WgpuInstance.cpp
	src/detail/BufferArena.cpp
	src/detail/BufferPage.cpp
	src/detail/BufferPool.cpp
)

target_include_directories(renderer PUBLIC include)

target_link_libraries(renderer PUBLIC core math)

if(NOT EMSCRIPTEN)
	target_link_libraries(renderer PUBLIC dawn::webgpu_dawn)
else()
	target_compile_options(renderer PUBLIC "--use-port=emdawnwebgpu")
	target_link_options(renderer PUBLIC "--use-port=emdawnwebgpu")
endif()
