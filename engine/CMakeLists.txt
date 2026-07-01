add_library(engine STATIC
    src/Schedule.cpp
    src/MainPlugin.cpp
    src/ThreadPoolPlugin.cpp
    src/TimePlugin.cpp
    src/GlfwPlugin.cpp
    src/WindowPlugin.cpp
    src/InputPlugin.cpp
    src/HierarchyPlugin.cpp
    src/TransformPlugin.cpp
    src/RenderPlugin.cpp
    src/GpuMetricsPlugin.cpp
    src/ExtractPlugin.cpp
    src/SurfacePlugin.cpp
    src/ViewPlugin.cpp
    src/CameraPlugin.cpp
    src/RenderLayers.cpp
    src/VisibilityPlugin.cpp
    src/ObjectPlugin.cpp
    src/PointCloudPlugin.cpp
    src/BlitPlugin.cpp
    src/EdlPlugin.cpp
    src/GaussianSplatPlugin.cpp
    src/GaussianSplatPluginOld.cpp
    src/RadixSort.cpp
)

target_include_directories(engine PUBLIC include)

target_link_libraries(engine PUBLIC core math graphics platform EnTT::EnTT)

