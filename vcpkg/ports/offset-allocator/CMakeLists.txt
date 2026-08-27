cmake_minimum_required(VERSION 3.16)
project(offset-allocator CXX)

add_library(offset-allocator STATIC offsetAllocator.cpp)
target_compile_features(offset-allocator PUBLIC cxx_std_17)
target_include_directories(offset-allocator PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
    "$<INSTALL_INTERFACE:include>")

include(GNUInstallDirs)

install(TARGETS offset-allocator
    EXPORT offset-allocator-targets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")

install(FILES offsetAllocator.hpp
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

install(EXPORT offset-allocator-targets
    FILE offset-allocator-config.cmake
    NAMESPACE offset-allocator::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/offset-allocator")
