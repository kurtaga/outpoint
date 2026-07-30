add_library(engine STATIC
    src/Schedule.cpp
    src/MainPlugin.cpp
    src/ThreadPoolPlugin.cpp
    src/TimePlugin.cpp
    src/FileSystemPlugin.cpp
    src/GlfwPlugin.cpp
    src/WindowPlugin.cpp
    src/InputPlugin.cpp
    src/HierarchyPlugin.cpp
    src/TransformPlugin.cpp
    src/RenderPlugin.cpp
    src/DrawContext.cpp
    src/ExtractPlugin.cpp
    src/SurfacePlugin.cpp
    src/ViewPlugin.cpp
    src/CameraPlugin.cpp
    src/CameraControllerPlugin.cpp
    src/FlyCameraController.cpp
    src/GlobeCameraController.cpp
    src/RenderLayers.cpp
    src/VisibilityPlugin.cpp
    src/ObjectPlugin.cpp
    src/PointCloudPlugin.cpp
    src/RadixSort.cpp
    src/GaussianSplatPlugin.cpp
    src/BlitPlugin.cpp
    src/EdlPlugin.cpp
)

target_include_directories(engine PUBLIC include)

target_link_libraries(engine PUBLIC core math graphics platform EnTT::EnTT)

# Escaped quotes so the macro is a C++ string literal.
if(EMSCRIPTEN)
    # On web the assets are baked into Emscripten's virtual FS via --preload-file
    # on the executable (see the web test target); mount that virtual path.
    target_compile_definitions(engine PRIVATE
        "OP_ENGINE_ASSETS_DIRECTORY=\"/assets/engine\"")
else()
    target_compile_definitions(engine PRIVATE
        "OP_ENGINE_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")
endif()

