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
        SHA512 29ca292e6ff1250b5febe603ef986d9e3a61a10d0b6e17a8b7d5a20513ff77e09701953aacb17e1a617165640f82d85dea9363f4c86f5900eabcc0828092c18c
        HEAD_REF main
)

# cesium-native doesn't provide a convenient way to turn off
# warning-as-error, but compiling with clang can produce a spew of
# errors

vcpkg_cmake_configure(
        SOURCE_PATH "${SOURCE_PATH}"
        OPTIONS
        -DCESIUM_USE_EZVCPKG=OFF
        --compile-no-warning-as-error
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH share/cesium-native/cmake PACKAGE_NAME cesium-native)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")