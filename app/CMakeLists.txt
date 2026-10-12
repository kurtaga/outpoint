add_executable(app
    src/App.cpp
    src/main.cpp
)

target_include_directories(app PRIVATE include)

target_link_libraries(app PRIVATE engine tiles3d ui)

if(EMSCRIPTEN)
    target_compile_definitions(app PRIVATE "OP_APP_ASSETS_DIRECTORY=\"/assets/app\"")
    # Static hosts serve "/" from index.html, and the emitted .js/.wasm names
    # are baked into the glue, so renaming after the fact breaks the loader.
    set_target_properties(app PROPERTIES OUTPUT_NAME "index" SUFFIX ".html")

    # Package the asset trees into MEMFS at the virtual paths the mounts expect.
    # engine/assets carries shaders + demo splats; ui/assets carries fonts.
    target_link_options(app PRIVATE
        "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/../engine/assets@/assets/engine"
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/../ui/assets@/assets/ui"
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets/app")
else()
    target_compile_definitions(app PRIVATE
        "OP_APP_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")

    add_custom_command(TARGET app POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
                    "$<TARGET_FILE_DIR:app>/assets"
            COMMAND ${CMAKE_COMMAND} -E rm -rf
                    "$<TARGET_FILE_DIR:app>/assets/splats"
            COMMAND ${CMAKE_COMMAND} -E create_symlink
                    "${CMAKE_SOURCE_DIR}/engine/assets/splats"
                    "$<TARGET_FILE_DIR:app>/assets/splats"
            VERBATIM
    )
endif()
