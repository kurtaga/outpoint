# CMake building blocks
# 1. Variables
# set(VAR_NAME value) - sets a variable.
# ${VAR_NAME} - references a variable.
# 2. Cache variables
# set(VAR_NAME value CACHE TYPE "A description of what VAR_NAME is") - sets a cache variable.
# Cache variables are stored in the CMakeCache.txt file and persist across CMake runs.
# 3. Built-in commands
# project(), add_library(), etc.
# 4. Functions
# A function defines a custom command.
# function(my_func ARG1 ARG2)
#   # function body
# endfunction()
# my_func(value1 value2) - call the function with arguments.
# 5. Macros
# A macro is similar to a function but does not have its own scope.
# macro(my_macro ARG1 ARG2)
#   # macro body
# endmacro()
# my_macro(value1 value2) - call the macro with arguments.
# 6. Targets
# A target is an executable or library that CMake builds.
# add_executable(my_exe ...) or add_library(my_lib ...) - creates a target.
# Targets have properties set via target_*() commands.
# These commands take a usage requirement specifier that controls propagation:
# - PUBLIC: applies to this target and its dependents.
# - PRIVATE: applies to this target only.
# - INTERFACE: applies to dependents only.
# set_target_properties() sets target-specific properties (output name, suffix, etc.)
# that don't propagate, so it doesn't take usage requirements.
# 7. Control flow
# if(), foreach(), while(), etc. - control the flow of the CMake script.
# Conditions support built-in test keywords:
# - TARGET target_name - true if the target exists.
# - EXISTS path - true if the file or directory exists.
# - DEFINED var - true if the variable is defined.

add_library(core STATIC
	src/Assert.cpp
	src/Hash.cpp
	src/Log.cpp
	src/ThreadPool.cpp
	src/Time.cpp
)

target_include_directories(core PUBLIC include)

# Does not actually link spdlog to core, but ensures that core depends on spdlog.
# So it propagates include directories, compile options and the actual library to link.
target_link_libraries(core PUBLIC spdlog::spdlog)
