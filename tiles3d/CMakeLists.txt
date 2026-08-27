# cesium-native's config does find_dependency(CURL) unless the consumer sets
# this to match the build. We build with curl disabled on the web.
if(EMSCRIPTEN)
    set(CESIUM_DISABLE_CURL ON)
endif()

find_package(cesium-native CONFIG REQUIRED)

add_library(tiles3d STATIC
    src/detail/FileSystemAssetAccessor.cpp
    src/detail/Gltf.cpp
    src/detail/ResourcePreparer.cpp
    src/TilesPlugin.cpp
)

target_include_directories(tiles3d PUBLIC include)

target_link_libraries(tiles3d PUBLIC engine)

target_link_libraries(tiles3d PRIVATE
    CesiumGltf
    CesiumGltfReader
    CesiumGltfContent
    Cesium3DTilesContent
    Cesium3DTilesSelection
    CesiumGeometry
    CesiumAsync
    CesiumRasterOverlays)

if(EMSCRIPTEN)
    # No libcurl on the web; the asset accessor uses Emscripten's Fetch API.
    target_sources(tiles3d PRIVATE src/detail/FetchAssetAccessor.cpp)
    target_link_options(tiles3d PUBLIC "-sFETCH=1")
else()
    target_link_libraries(tiles3d PRIVATE CesiumCurl)
endif()
