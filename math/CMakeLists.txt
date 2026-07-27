add_library(math STATIC
    src/Aabb.cpp
    src/Ellipsoid.cpp
)

target_include_directories(math PUBLIC include)

target_link_libraries(math PUBLIC core glm::glm)