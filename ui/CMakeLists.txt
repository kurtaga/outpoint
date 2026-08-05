add_library(ui STATIC
    src/UiPlugin.cpp
    src/DockingPlugin.cpp
    src/MenuBar.cpp
    src/ViewerPlugin.cpp
    src/EntitiesWindow.cpp
    src/ComponentsWindow.cpp
    src/FrameWindow.cpp
)

target_include_directories(ui PUBLIC include)

# TODO: understand better how GLFW and Dawn integrate here.
# Basically how find_package (in root CMakeLists.txt) works.
# Technically we could not explicitly specify Dawn and GLFW and it would
# work due to transitive propagation.
target_link_libraries(ui
    PUBLIC engine imgui::imgui dawn::webgpu_dawn
    PRIVATE glfw tiles3d)

# Escaped quotes so the macro is a C++ string literal.
target_compile_definitions(ui PRIVATE
    "OP_UI_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")