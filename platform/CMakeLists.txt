add_library(platform STATIC
    src/Glfw.cpp
    src/Window.cpp
    src/detail/GlfwInputMappings.cpp
    src/detail/GlfwLifetime.cpp
)

target_include_directories(platform PUBLIC include)

target_link_libraries(platform PUBLIC core)

if(EMSCRIPTEN)
    # GLFW comes from Emscripten's built-in port (maps the window to a <canvas>),
    # not a linked library. Needed at compile (headers) and link (JS impl);
    # PUBLIC so the final executable inherits the link flag.
    target_compile_options(platform PUBLIC "-sUSE_GLFW=3")
    target_link_options(platform PUBLIC "-sUSE_GLFW=3")
else()
    target_link_libraries(platform PRIVATE glfw)
endif()
