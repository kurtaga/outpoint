add_library(tiles3d STATIC
    src/detail/Gltf.cpp
    src/detail/ResourcePreparer.cpp
    src/detail/FetchAssetAccessor.cpp # web-only (guarded by __EMSCRIPTEN__)
    src/TilesPlugin.cpp
)

target_include_directories(tiles3d PUBLIC include)

target_link_libraries(tiles3d PUBLIC engine)

# CesiumCurl (libcurl) isn't built for wasm; on web we use FetchAssetAccessor
# (emscripten_fetch) instead — see src/detail/FetchAssetAccessor.cpp.
if(EMSCRIPTEN)
    target_link_libraries(tiles3d PRIVATE
        CesiumGltf
        CesiumGltfReader
        CesiumGltfContent
        Cesium3DTilesContent
        Cesium3DTilesSelection
        CesiumGeometry
        CesiumAsync
        CesiumRasterOverlays)
else()
    target_link_libraries(tiles3d PRIVATE
        CesiumGltf
        CesiumGltfReader
        CesiumGltfContent
        Cesium3DTilesContent
        Cesium3DTilesSelection
        CesiumGeometry
        CesiumAsync
        CesiumCurl
        CesiumRasterOverlays)
endif()
