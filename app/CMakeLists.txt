add_executable(app
    src/App.cpp
    src/main.cpp
)

target_include_directories(app PRIVATE include)

target_link_libraries(app PRIVATE engine tiles3d)

# Copy shaders next to executable so app finds them at runtime.
add_custom_command(TARGET app POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets/shaders"
        "$<TARGET_FILE_DIR:app>/assets/shaders"
)
