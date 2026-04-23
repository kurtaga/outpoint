add_library(tiles3d STATIC
	src/detail/Content.cpp
	src/detail/ResourcePreparer.cpp
	src/detail/Tileset.cpp
)

target_include_directories(tiles3d PUBLIC include)

target_link_libraries(tiles3d PUBLIC
	engine
	Cesium3DTilesSelection
	Cesium3DTilesContent
	CesiumAsync
	CesiumCurl
	CesiumGltf
	CesiumGltfContent
)
