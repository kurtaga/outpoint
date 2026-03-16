add_library(platform STATIC
	src/Glfw.cpp
	src/Window.cpp
	src/detail/GlfwInputMappings.cpp
	src/detail/GlfwLifetime.cpp
)

target_include_directories(platform PUBLIC include)

target_link_libraries(platform PUBLIC core)

if(NOT EMSCRIPTEN)
	target_link_libraries(platform PUBLIC glfw)
else()
	target_compile_options(platform PUBLIC "-sUSE_GLFW=3")
	target_link_options(platform PUBLIC "-sUSE_GLFW=3")
endif()