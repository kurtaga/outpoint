add_executable(app
    src/App.cpp
    src/main.cpp
)

target_include_directories(app PRIVATE include)

if(EMSCRIPTEN)
    # No tiles3d on web yet (cesium-native deferred). Asyncify + emdawnwebgpu +
    # GLFW/freetype ports are all inherited transitively (engine -> graphics,
    # ui -> imgui). Bake the shader/font assets into the virtual FS.
    target_link_libraries(app PRIVATE engine ui tiles3d)
    target_compile_definitions(app PRIVATE "OP_APP_ASSETS_DIRECTORY=\"/assets/app\"")
    target_link_options(app PRIVATE
        -sALLOW_MEMORY_GROWTH=1
        -sPTHREAD_POOL_SIZE=8
        -sFETCH=1   # emscripten_fetch, used by tiles3d's FetchAssetAccessor
        "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/engine/assets@/assets/engine"
        "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/ui/assets@/assets/ui"
        # Minimal custom HTML shell (just a canvas) instead of emscripten's
        # default page with its logo/status/progress/output boilerplate.
        "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/shell.html")

    # Ninja only re-links when the linker's object/library inputs change, and it
    # does NOT track --preload-file assets. Without this, editing a shader/font
    # leaves the baked-in index.data stale (the edit silently never ships). List
    # the preloaded assets as LINK_DEPENDS so any asset change forces a re-link,
    # which re-runs the emscripten file packager and regenerates index.data.
    # CONFIGURE_DEPENDS re-globs when asset files are added or removed.
    file(GLOB_RECURSE OP_WEB_PRELOAD_ASSETS CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/engine/assets/*"
        "${CMAKE_SOURCE_DIR}/ui/assets/*")
    # Also relink when the HTML shell changes (emcc bakes it in at link time).
    set_target_properties(app PROPERTIES LINK_DEPENDS
        "${OP_WEB_PRELOAD_ASSETS};${CMAKE_CURRENT_SOURCE_DIR}/shell.html")

    # index.{html,js,wasm} so serving build/web/ opens it at the site root.
    set_target_properties(app PROPERTIES SUFFIX ".html" OUTPUT_NAME "index")
else()
    target_link_libraries(app PRIVATE engine ui tiles3d)

    # Escaped quotes so the macro is a C++ string literal.
    target_compile_definitions(app PRIVATE
        "OP_APP_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")

    add_custom_command(TARGET app POST_BUILD
            # Ensure the parent exists,
            # as create_symlink does not create missing parent directories.
            COMMAND ${CMAKE_COMMAND} -E make_directory
                    "$<TARGET_FILE_DIR:app>/assets"
            # Demo splat assets.
            COMMAND ${CMAKE_COMMAND} -E rm -rf
                    "$<TARGET_FILE_DIR:app>/assets/splats"
            COMMAND ${CMAKE_COMMAND} -E create_symlink
                    "${CMAKE_SOURCE_DIR}/engine/assets/splats"
                    "$<TARGET_FILE_DIR:app>/assets/splats"
            VERBATIM
    )
endif()
