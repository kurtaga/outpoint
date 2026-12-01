 cmake_minimum_required(VERSION 3.28)

 set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

 project(outpoint CXX)

 set(CMAKE_CXX_STANDARD 23)
 set(CMAKE_CXX_STANDARD_REQUIRED ON)
 set(CMAKE_CXX_EXTENSIONS OFF)

 option(OP_ENABLE_TRACY "Enable Tracy profiler" ON)

 add_subdirectory(core)
 add_subdirectory(math)
 add_subdirectory(platform)
 add_subdirectory(graphics)
 add_subdirectory(ui)
 add_subdirectory(engine)
 add_subdirectory(gltf)
 add_subdirectory(tiles3d)
 add_subdirectory(examples)