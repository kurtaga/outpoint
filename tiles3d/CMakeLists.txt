add_library(tiles3d STATIC
    src/Tiles3dPlugin.cpp
    src/detail/Content.cpp
    src/detail/ResourcePreparer.cpp
    src/detail/TilesetStream.cpp
)

target_include_directories(tiles3d PUBLIC include)

target_link_libraries(tiles3d PUBLIC engine Cesium3DTilesSelection CesiumAsync CesiumGltf)
target_link_libraries(tiles3d PRIVATE Cesium3DTilesContent CesiumCurl CesiumGltfContent)