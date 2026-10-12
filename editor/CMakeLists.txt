add_library(editor STATIC
src/Ellipsoid.cpp
)

target_include_directories(editor PUBLIC include)

target_link_libraries(editor PUBLIC ui)