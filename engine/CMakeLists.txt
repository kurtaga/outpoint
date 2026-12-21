add_library(engine STATIC
    src/Schedule.cpp
    src/MainPlugin.cpp
    src/ThreadPoolPlugin.cpp
    src/FramePlugin.cpp
    src/FileSystemPlugin.cpp
    src/PlatformPlugin.cpp
    src/WindowPlugin.cpp
    src/InputPlugin.cpp
    src/HierarchyPlugin.cpp
    src/TransformPlugin.cpp
    src/RenderPlugin.cpp
    src/ExtractPlugin.cpp
    src/SurfacePlugin.cpp
    src/ViewPlugin.cpp
    src/CameraPlugin.cpp
    src/CameraControllerPlugin.cpp
    src/FlyCameraController.cpp
    src/OrbitCameraController.cpp
    src/GlobeCameraController.cpp
    src/ReadbackPlugin.cpp
    src/DepthPickingPlugin.cpp
    src/RenderLayers.cpp
    src/VisibilityPlugin.cpp
    src/PickingPlugin.cpp
    src/ObjectPlugin.cpp
    src/PointCloudPlugin.cpp
    src/PointSplattingPlugin.cpp
    src/SurfaceSplattingPlugin.cpp
    src/ScanPlugin.cpp
    src/RadixSortPlugin.cpp
    src/GaussianCloudPlugin.cpp
    src/GaussianSplattingPlugin.cpp
    src/CompositePlugin.cpp
    src/EdlPlugin.cpp
)

target_include_directories(engine PUBLIC include)

find_package(EnTT CONFIG REQUIRED)

target_link_libraries(engine PUBLIC core math graphics platform EnTT::EnTT)

# Escaped quotes so the macro is a C++ string literal.
if(EMSCRIPTEN)
    target_compile_definitions(engine PRIVATE
        "OP_ENGINE_ASSETS_DIRECTORY=\"/assets/engine\"")
    # Executables that link engine get its assets preloaded.
    target_link_options(engine INTERFACE
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets/engine")
else()
    target_compile_definitions(engine PRIVATE
        "OP_ENGINE_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")
endif()

