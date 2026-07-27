add_library(ui STATIC
    src/detail/ImGuiContextLifetime.cpp
    src/Overlay.cpp
)

target_include_directories(ui PUBLIC include)

# TODO: understand better how GLFW and Dawn integrate here.
# Basically how find_package (in root CMakeLists.txt) works.
# Technically we could not explicitly specify Dawn and GLFW and it would
# work due to transitive propagation.
target_link_libraries(ui
    PUBLIC imgui::imgui dawn::webgpu_dawn core
    PRIVATE glfw)
