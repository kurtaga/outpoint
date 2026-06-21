 cmake_minimum_required(VERSION 3.28)

 project(outpoint CXX)

 set(CMAKE_CXX_STANDARD 20)
 set(CMAKE_CXX_STANDARD_REQUIRED ON)
 set(CMAKE_CXX_EXTENSIONS OFF)

 find_package(spdlog CONFIG REQUIRED)
 find_package(glm CONFIG REQUIRED)
 find_package(EnTT CONFIG REQUIRED)
 find_package(glfw3 CONFIG REQUIRED)
 find_package(Dawn CONFIG REQUIRED)
 find_package(cesium-native CONFIG REQUIRED)

 add_subdirectory(core)
 add_subdirectory(math)
 add_subdirectory(platform)
 add_subdirectory(renderer)
 add_subdirectory(engine)
 # add_subdirectory(tiles3d)
 add_subdirectory(app)