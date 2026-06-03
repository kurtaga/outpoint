add_library(engine STATIC
    src/CameraPlugin.cpp
    src/GlfwPlugin.cpp
    src/HierarchyPlugin.cpp
    src/InputPlugin.cpp
    src/RenderGraphPlugin.cpp
    src/RenderLayers.cpp
    src/RenderPlugin.cpp
    src/Schedule.cpp
    src/ThreadPoolPlugin.cpp
    src/TimePlugin.cpp
    src/TransformPlugin.cpp
    src/WindowPlugin.cpp
    src/World.cpp
    src/HelloTrianglePlugin.cpp
    src/PipelineFamily.cpp
    src/PointCloudPlugin.cpp
src/ObjectPlugin.cpp
include/engine/Type.hpp
)

target_include_directories(engine PUBLIC include)

target_link_libraries(engine PUBLIC core math renderer platform EnTT::EnTT)

