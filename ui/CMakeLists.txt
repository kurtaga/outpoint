add_library(ui STATIC
    src/UiPlugin.cpp
    src/Widgets.cpp
)

target_include_directories(ui PUBLIC include)

if(EMSCRIPTEN)
    # ImGui isn't a CMake project (just source files), and vcpkg's imgui[freetype]
    # has known wasm issues — so build it ourselves from FetchContent: core +
    # the GLFW and WebGPU backends + the freetype rasterizer. The backends target
    # the Emscripten GLFW port and emdawnwebgpu (Dawn API); freetype comes from
    # Emscripten's own port.
    include(FetchContent)
    FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.92.8-docking
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(imgui)

    add_library(op_imgui STATIC
        "${imgui_SOURCE_DIR}/imgui.cpp"
        "${imgui_SOURCE_DIR}/imgui_draw.cpp"
        "${imgui_SOURCE_DIR}/imgui_tables.cpp"
        "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_wgpu.cpp"
        "${imgui_SOURCE_DIR}/misc/freetype/imgui_freetype.cpp")
    target_include_directories(op_imgui PUBLIC
        "${imgui_SOURCE_DIR}"
        "${imgui_SOURCE_DIR}/backends")
    target_compile_definitions(op_imgui PUBLIC
        IMGUI_ENABLE_FREETYPE
        IMGUI_IMPL_WEBGPU_BACKEND_DAWN) # emdawnwebgpu = Dawn's webgpu.h
    # Ports needed to COMPILE the backends (webgpu/glfw headers) + freetype, and
    # to LINK their impl. PUBLIC so consumers (the app exe) inherit them.
    target_compile_options(op_imgui PUBLIC
        "--use-port=emdawnwebgpu" "-sUSE_GLFW=3" "-sUSE_FREETYPE=1")
    target_link_options(op_imgui PUBLIC
        "--use-port=emdawnwebgpu" "-sUSE_GLFW=3" "-sUSE_FREETYPE=1")
    add_library(imgui::imgui ALIAS op_imgui)

    target_link_libraries(ui PUBLIC engine imgui::imgui)
    target_compile_definitions(ui PRIVATE "OP_UI_ASSETS_DIRECTORY=\"/assets/ui\"")
else()
    # TODO: understand better how GLFW and Dawn integrate here.
    # Basically how find_package (in root CMakeLists.txt) works.
    # Technically we could not explicitly specify Dawn and GLFW and it would
    # work due to transitive propagation.
    target_link_libraries(ui
        PUBLIC engine imgui::imgui dawn::webgpu_dawn
        PRIVATE glfw)

    # Escaped quotes so the macro is a C++ string literal.
    target_compile_definitions(ui PRIVATE
        "OP_UI_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")
endif()
