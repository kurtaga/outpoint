add_library(core STATIC
    src/Assert.cpp
    src/FileSystem.cpp
    src/Hash.cpp
    src/Log.cpp
    src/ScopedTimer.cpp
    src/ThreadPool.cpp
    src/Time.cpp
)

target_include_directories(core PUBLIC include)

target_link_libraries(core PRIVATE spdlog::spdlog)
