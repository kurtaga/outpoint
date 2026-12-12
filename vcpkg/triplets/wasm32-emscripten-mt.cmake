# Ported from:
# https://github.com/CesiumGS/cesium-native/blob/main/extern/vcpkg/triplets/wasm64-emscripten-cesium.cmake.
set(VCPKG_ENV_PASSTHROUGH_UNTRACKED EMSCRIPTEN_ROOT EMSDK PATH EM_CONFIG)

if(NOT DEFINED ENV{EMSCRIPTEN_ROOT})
   find_path(EMSCRIPTEN_ROOT "emcc")
else()
   set(EMSCRIPTEN_ROOT "$ENV{EMSCRIPTEN_ROOT}")
endif()

if(NOT EMSCRIPTEN_ROOT)
   if(NOT DEFINED ENV{EMSDK})
      message(FATAL_ERROR "The emcc compiler not found in PATH")
   endif()
   set(EMSCRIPTEN_ROOT "$ENV{EMSDK}/upstream/emscripten")
endif()

if(NOT EXISTS "${EMSCRIPTEN_ROOT}/cmake/Modules/Platform/Emscripten.cmake")
   message(FATAL_ERROR "Emscripten.cmake toolchain file not found")
endif()

set(VCPKG_TARGET_ARCHITECTURE wasm32)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Emscripten)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${EMSCRIPTEN_ROOT}/cmake/Modules/Platform/Emscripten.cmake")

# These lines are the key difference between this triplet and the wasm32-emscripten that comes with vcpkg.
# They set specific compiler and linker flags needed to use cesium-native on the web, particularly as part of Unity.
set(_configureFlags "-pthread -msimd128 -mnontrapping-fptoint -mbulk-memory -fwasm-exceptions -sSUPPORT_LONGJMP=wasm -DSIZEOF_SIZE_T=4")

set(_configureOptions "")

# The triplet is evaluated per port (PORT is set). Build imgui's GLFW backend
# against contrib.glfw3, the GLFW port the platform module uses on the web,
# instead of Emscripten's built-in GLFW.
if(PORT STREQUAL "imgui")
    string(APPEND _configureFlags " --use-port=contrib.glfw3")
    # contrib.glfw3's emscripten_glfw3.h needs C++17, but imgui's CMakeLists only
    # asks for cxx_std_11. CMake appends -std=gnu++11 after CMAKE_CXX_FLAGS, so a
    # -std flag there would be overridden; raise the target standard instead.
    list(APPEND _configureOptions -DCMAKE_CXX_STANDARD=17)
endif()

set(VCPKG_CMAKE_CONFIGURE_OPTIONS -DCMAKE_C_FLAGS=${_configureFlags} -DCMAKE_CXX_FLAGS=${_configureFlags} -DCMAKE_EXE_LINKER_FLAGS=${_configureFlags} ${_configureOptions})
