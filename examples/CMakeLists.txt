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
        # TODO
    endif()
endfunction()


outpoint_add_example(point_cloud_viewer SOURCES
    point_cloud_viewer/PointCloudViewer.cpp)

