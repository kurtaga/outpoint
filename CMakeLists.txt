cmake_minimum_required(VERSION 3.20)
project(outpoint CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# External
add_subdirectory("D:/Libraries/spdlog/v1.17.0" spdlog EXCLUDE_FROM_ALL)
add_subdirectory("D:/Libraries/glm/v1.0.1" glm EXCLUDE_FROM_ALL)
add_subdirectory("D:/Libraries/entt/v3.15.0" entt EXCLUDE_FROM_ALL)
if(NOT EMSCRIPTEN)
	add_subdirectory("D:/Libraries/glfw/v3.4" glfw EXCLUDE_FROM_ALL)
	find_package(Threads REQUIRED)
	list(APPEND CMAKE_PREFIX_PATH "D:/Libraries/dawn/v20260314.172652/install")
	find_package(Dawn REQUIRED)
endif()

add_subdirectory(core)
add_subdirectory(math)
add_subdirectory(platform)
add_subdirectory(renderer)
add_subdirectory(engine)
add_subdirectory(app)
