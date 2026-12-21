function(outpoint_add_example target)
    cmake_parse_arguments(PARSE_ARGV 1 EXAMPLE "" "" "SOURCES;ASSETS")

    add_executable(${target} ${EXAMPLE_SOURCES})
    target_link_libraries(${target} PRIVATE engine gltf ui)

    if(EMSCRIPTEN)
        target_compile_definitions(${target} PRIVATE
            "OP_EXAMPLES_ASSETS_DIRECTORY=\"/assets/examples\"")
        set_target_properties(${target} PROPERTIES SUFFIX ".html")
        target_link_options(${target} PRIVATE
            "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html")
        foreach(asset IN LISTS EXAMPLE_ASSETS)
            target_link_options(${target} PRIVATE
                "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}@/assets/examples/${asset}")
        endforeach()
    else()
        target_compile_definitions(${target} PRIVATE
            "OP_EXAMPLES_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")
    endif()
endfunction()

outpoint_add_example(point_cloud_viewer
    SOURCES PointCloudViewer.cpp
    ASSETS lion.glb)

outpoint_add_example(gaussian_splat_viewer
    SOURCES GaussianSplatViewer.cpp
    ASSETS skull.glb)
