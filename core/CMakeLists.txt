find_package(spdlog CONFIG REQUIRED)
find_package(Tracy CONFIG REQUIRED)

add_library(core STATIC
    src/Assert.cpp
    src/FileSystem.cpp
    src/Log.cpp
src/TracyMemoryProfiler.cpp
    src/ScopedTimer.cpp
    src/ThreadPool.cpp
    src/Time.cpp
)

target_include_directories(core PUBLIC include)

target_link_libraries(core PRIVATE spdlog::spdlog)

# FIXME: (issue #7) wait for this known, annoying issue to be resolved
# https://github.com/microsoft/vcpkg/issues/36725.
if(OP_ENABLE_TRACY)
    target_link_libraries(core PUBLIC Tracy::TracyClient)

    target_compile_definitions(core PUBLIC OP_ENABLE_TRACY)
else()
    # For temporary fix, always include Tracy headers.
    # TODO: understand this generator expression below.
    target_include_directories(core SYSTEM PUBLIC
        $<TARGET_PROPERTY:Tracy::TracyClient,INTERFACE_INCLUDE_DIRECTORIES>)
endif()
