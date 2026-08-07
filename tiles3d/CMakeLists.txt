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
    CesiumCurl
    CesiumRasterOverlays)
