 cmake_minimum_required(VERSION 3.28)

 project(outpoint CXX)

 set(CMAKE_CXX_STANDARD 23)
 set(CMAKE_CXX_STANDARD_REQUIRED ON)
 set(CMAKE_CXX_EXTENSIONS OFF)

 option(OP_ENABLE_TRACY "Enable the Tracy profiler" ON)

 find_package(spdlog CONFIG REQUIRED)
 find_package(Tracy CONFIG REQUIRED)
 # TODO: unify glm config project-wide.
 # cesium-native forces GLM_FORCE_XYZW_ONLY and other macros on its INTERFACE.
 # Modules tiles3d and app use glm compiled with those macros,
 # while modules like math and engine compile glm with the default config.
 # Thus, glm types are defined two different ways, which is a ODR violation.
 find_package(glm CONFIG REQUIRED)
 find_package(EnTT CONFIG REQUIRED)
 find_package(glfw3 CONFIG REQUIRED)
 find_package(Dawn CONFIG REQUIRED)
 find_package(cesium-native CONFIG REQUIRED)
 find_package(imgui CONFIG REQUIRED)

 add_subdirectory(core)
 add_subdirectory(math)
 add_subdirectory(platform)
 add_subdirectory(graphics)
 add_subdirectory(ui)
 add_subdirectory(engine)
 add_subdirectory(tiles3d)
 add_subdirectory(app)