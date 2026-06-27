vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO sebbbi/OffsetAllocator
    REF 3610a7377088b1e8c8f1525f458c96038a4e6fc0
    SHA512 8e303a406897c259b4d5d1cec0c2fdd261c51c4ca879fecee4b65da9b4d8d7c7822a4ecfc70bdc1346632e04c6194baffecc07be43a2ec19774f7c3342799bc5
    HEAD_REF main
)

# Upstream's CMakeLists references an undefined macro and ships no install/export
# rules, so build it with our own (copied in).
file(COPY "${CMAKE_CURRENT_LIST_DIR}/CMakeLists.txt" DESTINATION "${SOURCE_PATH}")

vcpkg_cmake_configure(SOURCE_PATH "${SOURCE_PATH}")
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME offset-allocator
    CONFIG_PATH lib/cmake/offset-allocator)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
