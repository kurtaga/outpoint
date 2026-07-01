add_executable(app
    src/App.cpp
    src/main.cpp
)

target_include_directories(app PRIVATE include)

target_link_libraries(app PRIVATE engine tiles3d)

add_custom_command(TARGET app POST_BUILD
        # Ensure the parent exists,
        # as create_symlink does not create missing parent directories.
        COMMAND ${CMAKE_COMMAND} -E make_directory
                "$<TARGET_FILE_DIR:app>/assets"
        COMMAND ${CMAKE_COMMAND} -E rm -rf
                "$<TARGET_FILE_DIR:app>/assets/shaders"
        # TODO: symlink works for now, as there is only engine's shaders folder.
        # The moment we add another shaders folder (for example in app)
        # we should probably copy-merge.
        COMMAND ${CMAKE_COMMAND} -E create_symlink
                "${CMAKE_SOURCE_DIR}/engine/assets/shaders"
                "$<TARGET_FILE_DIR:app>/assets/shaders"
        # Demo splat assets.
        COMMAND ${CMAKE_COMMAND} -E rm -rf
                "$<TARGET_FILE_DIR:app>/assets/splats"
        COMMAND ${CMAKE_COMMAND} -E create_symlink
                "${CMAKE_SOURCE_DIR}/engine/assets/splats"
                "$<TARGET_FILE_DIR:app>/assets/splats"
        VERBATIM
)
