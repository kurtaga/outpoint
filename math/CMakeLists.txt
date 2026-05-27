add_library(math STATIC
    src/Aabb.cpp
    src/Frustum.cpp
)

target_include_directories(math PUBLIC include)

target_link_libraries(math PUBLIC glm::glm)