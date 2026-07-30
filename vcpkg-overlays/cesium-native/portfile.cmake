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
        SHA512 94b6f3e5d8668c948d18ad831e86a96e980462c65330816718a851fed8f10a02f943cdcf1c93016dc0f62749c4591777f26ad80b532aa2b1b66a1225b0733479
        HEAD_REF main
)

# cesium-native only auto-enables its wasm code paths (disabling curl / httplib /
# asmjit) when CMAKE_TOOLCHAIN_FILE is literally "Emscripten.cmake" — which is
# true for their `emcmake` CI, but NOT here: as a vcpkg port the toolchain is
# vcpkg.cmake (chainloading Emscripten). So force CESIUM_TARGET_WASM on the wasm
# triplet to reproduce what their emscripten build does.
set(CESIUM_WASM_OPTIONS "")
if(VCPKG_TARGET_ARCHITECTURE STREQUAL "wasm32")
    set(CESIUM_WASM_OPTIONS -DCESIUM_TARGET_WASM=ON)
endif()

# cesium-native doesn't provide a convenient way to turn off
# warning-as-error, but compiling with clang can produce a spew of
# errors

vcpkg_cmake_configure(
        SOURCE_PATH "${SOURCE_PATH}"
        OPTIONS
        -DCESIUM_USE_EZVCPKG=OFF
        --compile-no-warning-as-error
        ${CESIUM_WASM_OPTIONS}
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH share/cesium-native/cmake PACKAGE_NAME cesium-native)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")