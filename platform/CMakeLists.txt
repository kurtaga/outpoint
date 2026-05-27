add_library(platform STATIC
    src/Glfw.cpp
    src/Window.cpp
    src/detail/GlfwInputMappings.cpp
    src/detail/GlfwLifetime.cpp
)

target_include_directories(platform PUBLIC include)

target_link_libraries(platform PUBLIC core)
target_link_libraries(platform PRIVATE glfw)
