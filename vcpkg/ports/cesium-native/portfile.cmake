vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
        FEATURES
        dependencies-only CESIUM_NATIVE_DEPS_ONLY
)

if(CESIUM_NATIVE_DEPS_ONLY)
    message(STATUS "skipping installation of cesium-native")
    set(VCPKG_POLICY_EMPTY_PACKAGE enabled)
    return()
endif()

vcpkg_from_github(
        OUT_SOURCE_PATH SOURCE_PATH
        REPO CesiumGS/cesium-native
        REF "v${VERSION}"
        SHA512 2ed594f7fa7aff96bd1af233a099e709d1013fc8ff3ec0c313a1414902bd23c043aa8573c891a22b18efb41b4c34ae8251cdfb4401a30c0e31693e1e73a7629e
        HEAD_REF main
)

# cesium-native doesn't provide a convenient way to turn off
# warning-as-error, but compiling with clang can produce a spew of
# errors

# cesium-native auto-detects wasm only when the toolchain file is literally
# Emscripten.cmake; under vcpkg it's vcpkg.cmake, so we set it explicitly.
set(CESIUM_WASM_OPTIONS "")
if(VCPKG_TARGET_IS_EMSCRIPTEN)
    set(CESIUM_WASM_OPTIONS -DCESIUM_TARGET_WASM=ON)
endif()

vcpkg_cmake_configure(
        SOURCE_PATH "${SOURCE_PATH}"
        OPTIONS
        -DCESIUM_USE_EZVCPKG=OFF
        ${CESIUM_WASM_OPTIONS}
        --compile-no-warning-as-error
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH share/cesium-native/cmake PACKAGE_NAME cesium-native)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")