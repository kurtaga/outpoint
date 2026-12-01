add_library(platform STATIC
    src/Glfw.cpp
    src/Window.cpp
    src/FileDialog.cpp
    src/detail/GlfwInputMappings.cpp
    src/detail/GlfwLifetime.cpp
)

target_include_directories(platform PUBLIC include)

target_link_libraries(platform PUBLIC core)

if(EMSCRIPTEN)
    target_compile_options(platform PUBLIC "--use-port=contrib.glfw3")
    target_link_options(platform PUBLIC "--use-port=contrib.glfw3")
else()
    find_package(glfw3 CONFIG REQUIRED)
    find_package(nfd CONFIG REQUIRED)
    target_link_libraries(platform PRIVATE glfw nfd::nfd)
endif()
