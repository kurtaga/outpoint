cmake_minimum_required(VERSION 3.25)
project(outpoint CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Paths to prebuilt external libraries ---
# Dawn and cesium-native are built separately (see scripts/).
# They must be built with the SAME config you are building outpoint with
# (MSVC ABI breaks when mixing Debug and Release STL types across libraries).
set(DAWN_DIR "C:/Users/alen/dev/dawn/install/Release"
	CACHE PATH "Prebuilt Dawn install prefix (point at install/Release or install/Debug)")
set(CESIUM_NATIVE_DIR "C:/Users/alen/dev/cesium-native/install/Release"
	CACHE PATH "Prebuilt cesium-native install prefix (point at install/Release or install/Debug)")

list(APPEND CMAKE_PREFIX_PATH "${DAWN_DIR}" "${CESIUM_NATIVE_DIR}")

# cesium-native's Config.cmake find_dependency()s 22 transitive libs
# (modp_b64, ada, draco, etc.) that it only installed into its OWN
# vcpkg_installed dir — not into its install prefix. Point CMake at
# that dir so outpoint can resolve them without duplicating in our vcpkg.json.
set(CESIUM_VCPKG_INSTALLED "C:/Users/alen/dev/cesium-native/build/vcpkg_installed/x64-windows-static-md"
	CACHE PATH "cesium-native's vcpkg_installed dir (for resolving its transitive deps)")
list(APPEND CMAKE_PREFIX_PATH "${CESIUM_VCPKG_INSTALLED}")

# --- vcpkg-provided dependencies ---
find_package(spdlog CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(EnTT CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)

# --- Prebuilt Dawn + cesium-native ---
find_package(Dawn CONFIG REQUIRED)
find_package(cesium-native CONFIG REQUIRED)

add_subdirectory(core)
add_subdirectory(math)
add_subdirectory(platform)
add_subdirectory(renderer)
add_subdirectory(engine)
add_subdirectory(tiles3d)
add_subdirectory(app)
