find_package(glm CONFIG REQUIRED)

add_library(math STATIC
    src/Ellipsoid.cpp
)

target_include_directories(math PUBLIC include)

target_link_libraries(math PUBLIC core glm::glm)

target_compile_definitions(math PUBLIC GLM_ENABLE_EXPERIMENTAL)