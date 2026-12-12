function(outpoint_add_example target)
    cmake_parse_arguments(EX "" "" "SOURCES" ${ARGN})

    add_executable(${target} ${EX_SOURCES})

    target_link_libraries(${target} PRIVATE engine gltf ui)

    if(EMSCRIPTEN)
        target_compile_definitions(${target}  PRIVATE "OP_EXAMPLES_ASSETS_DIRECTORY=\"/assets/examples\"")
    else()
        target_compile_definitions(${target}  PRIVATE
        "OP_EXAMPLES_ASSETS_DIRECTORY=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\"")
    endif()

    if(EMSCRIPTEN)
        set_target_properties(${target} PROPERTIES SUFFIX ".html")
        target_link_options(${target} PRIVATE
            "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
            "--preload-file=${CMAKE_SOURCE_DIR}/engine/assets@/assets/engine"
            "--preload-file=${CMAKE_SOURCE_DIR}/ui/assets@/assets/ui")
    endif()
endfunction()


outpoint_add_example(point_cloud_viewer SOURCES
    point_cloud_viewer/PointCloudViewer.cpp)

if(EMSCRIPTEN)
    target_link_options(point_cloud_viewer PRIVATE
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/assets/lion.glb@/assets/examples/lion.glb")
endif()
