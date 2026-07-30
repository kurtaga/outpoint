add_library(graphics STATIC
    src/WgpuInstance.cpp
    src/Surface.cpp
    src/Device.cpp
    src/ShaderPreprocessor.cpp
    src/PipelineCache.cpp
    src/CommandEncoder.cpp
    src/GpuProfiler.cpp
    src/detail/TracyWgpu.cpp
    src/TextureCache.cpp
)

target_include_directories(graphics PUBLIC include)

if(EMSCRIPTEN)
    include(FetchContent)

    # offset-allocator is a single .cpp + header; upstream ships no usable CMake,
    # so fetch the source and build a tiny target aliased to the native name.
    FetchContent_Declare(offset_allocator
        GIT_REPOSITORY https://github.com/sebbbi/OffsetAllocator.git
        GIT_TAG 3610a7377088b1e8c8f1525f458c96038a4e6fc0
        SOURCE_SUBDIR do-not-build)
    FetchContent_MakeAvailable(offset_allocator)
    add_library(offset_allocator_lib STATIC
        "${offset_allocator_SOURCE_DIR}/offsetAllocator.cpp")
    target_include_directories(offset_allocator_lib PUBLIC
        "${offset_allocator_SOURCE_DIR}")
    add_library(offset-allocator::offset-allocator ALIAS offset_allocator_lib)

    target_link_libraries(graphics PUBLIC core math
        offset-allocator::offset-allocator)

    # Dawn -> emdawnwebgpu port (provides <webgpu/webgpu_cpp.h> + JS impl).
    # -sASYNCIFY makes the blocking WaitAny GPU init legal on the browser main
    # thread; only init blocks (the frame loop uses emscripten_set_main_loop),
    # so the overhead is confined to startup. PUBLIC so executables inherit it.
    target_compile_options(graphics PUBLIC "--use-port=emdawnwebgpu")
    # JSPI (not ASYNCIFY) so the blocking WebGPU init can coexist with cesium's
    # -fwasm-exceptions (ASYNCIFY is incompatible with wasm exceptions). Chrome-only.
    target_link_options(graphics PUBLIC "--use-port=emdawnwebgpu" "-sJSPI")
else()
    find_package(offset-allocator CONFIG REQUIRED)

    # Explicitly also list core (even though it would propagate through math).
    # Don't rely on transitive propagation just because it "happens to work".
    target_link_libraries(graphics PUBLIC core math dawn::webgpu_dawn
     offset-allocator::offset-allocator)
endif()