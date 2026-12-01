add_library(gltf STATIC
    src/Gltf.cpp
    src/GltfPlugin.cpp
    src/Spawn.cpp
)

# cesium-native's config does find_dependency(CURL) unless told otherwise,
# but the web build has no curl.
if(EMSCRIPTEN)
    set(CESIUM_DISABLE_CURL ON)
endif()
find_package(cesium-native CONFIG REQUIRED)

target_include_directories(gltf PUBLIC include)


target_link_libraries(gltf
    PRIVATE
        CesiumGltf
        CesiumGltfReader
        CesiumGltfContent
    PUBLIC
        engine
)