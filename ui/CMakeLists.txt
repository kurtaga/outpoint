find_package(imgui CONFIG REQUIRED)

add_library(ui STATIC
    src/UiPlugin.cpp
    src/DockingPlugin.cpp
    src/MenuBar.cpp
    src/ViewerPlugin.cpp
)

target_include_directories(ui PUBLIC include)

target_link_libraries(ui
    PUBLIC engine imgui::imgui dawn::webgpu_dawn
    PRIVATE tiles3d)

if(NOT EMSCRIPTEN)
    # On the web, GLFW (contrib.glfw3) propagates transitively from platform.
    target_link_libraries(ui PRIVATE glfw)
endif()

if(EMSCRIPTEN)
    target_compile_definitions(ui PRIVATE
        "OP_UI_ASSETS_DIRECTORY=\"/assets/ui\"")
    # Executables that link ui get its assets preloaded.
    target_link_options(ui INTERFACE
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets/ui")
else()
    target_compile_definitions(ui PRIVATE
        "OP_UI_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")
endif()
