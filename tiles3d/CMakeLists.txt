cmake_minimum_required(VERSION 3.20)
project(outpoint_tiles3d CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Dependencies ---

if(NOT TARGET engine)
	add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../engine" engine EXCLUDE_FROM_ALL)
endif()

set(NLOHMANN_JSON_DIR "D:/Libraries/nlohmannjson/single_include")

if(EMSCRIPTEN)
	set(CESIUM_NATIVE_DIR "D:/Libraries/cesium-native/build-web")
else()
	set(CESIUM_NATIVE_DIR "D:/Libraries/cesium-native/install/release")
endif()

# --- Tiles3D library ---

add_library(tiles3d STATIC
	src/detail/Content.cpp
	src/detail/ResourcePreparer.cpp
	src/detail/Tileset.cpp
)

target_include_directories(tiles3d PUBLIC
	include
	${NLOHMANN_JSON_DIR}
	"${CESIUM_NATIVE_DIR}/include"
)

target_link_libraries(tiles3d PUBLIC engine)

# Cesium-native libraries
# TODO: once cesium-native wasm build is done, verify these paths
# and add the full list of required .a files for Emscripten.
if(NOT EMSCRIPTEN)
	file(GLOB CESIUM_LIBS "${CESIUM_NATIVE_DIR}/lib/*.lib")
	target_link_libraries(tiles3d PUBLIC ${CESIUM_LIBS})
endif()
