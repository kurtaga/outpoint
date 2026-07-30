 cmake_minimum_required(VERSION 3.28)

 project(outpoint CXX)

 set(CMAKE_CXX_STANDARD 23)
 set(CMAKE_CXX_STANDARD_REQUIRED ON)
 set(CMAKE_CXX_EXTENSIONS OFF)

 option(OP_ENABLE_TRACY "Enable the Tracy profiler" ON)

 # ----------------------------------------------------------------------------
 # Web (Emscripten) build. Hybrid dependency setup:
 #  - Dawn      -> emdawnwebgpu Emscripten port (graphics/CMakeLists)
 #  - GLFW      -> Emscripten's built-in GLFW port (platform/CMakeLists)
 #  - freetype  -> Emscripten's freetype port; ImGui -> FetchContent (ui/CMakeLists)
 #  - Tracy     -> headers-only via FetchContent (below)
 #  - everything else (spdlog/glm/entt/cesium-native + its tree) -> vcpkg, built
 #    for the wasm32-emscripten-cesium triplet (see the web preset + vcpkg.json
 #    !wasm32 gating + vcpkg-overlays-web).
 if(EMSCRIPTEN)
     set(OP_ENABLE_TRACY OFF CACHE BOOL "" FORCE)

     # Match cesium-native's wasm32-emscripten-cesium triplet flags project-wide
     # so OUR objects share cesium's ABI and link cleanly against the vcpkg-built
     # cesium libs. -pthread => Web Workers + SharedArrayBuffer (serve
     # cross-origin isolated, COOP/COEP; see web-spike/serve.py). -fwasm-exceptions
     # is the exception ABI cesium uses; -msimd128/-mbulk-memory match its codegen.
     add_compile_options(-pthread -fwasm-exceptions -msimd128 -mbulk-memory
         -mnontrapping-fptoint)
     add_link_options(-pthread -fwasm-exceptions -sSUPPORT_LONGJMP=wasm)

     include(FetchContent)

     # Shared C++ libs now come from vcpkg (built for the wasm triplet), giving a
     # SINGLE copy shared with cesium-native — no duplicate-symbol clashes.
     # (Dawn/GLFW/freetype/ImGui are NOT from vcpkg on web — Emscripten ports /
     # FetchContent in the module CMakeLists; they're gated out in vcpkg.json.)
     find_package(spdlog CONFIG REQUIRED)
     find_package(glm CONFIG REQUIRED)
     find_package(EnTT CONFIG REQUIRED)
     find_package(cesium-native CONFIG REQUIRED)

     # Tracy: headers only (vcpkg tracy is gated off on wasm). Macros no-op when
     # disabled; aliased to the native target name so module CMakeLists are
     # unchanged. SOURCE_SUBDIR points at a nonexistent dir so MakeAvailable
     # populates the sources WITHOUT building the Tracy client.
     FetchContent_Declare(tracy
         GIT_REPOSITORY https://github.com/wolfpld/tracy.git
         GIT_TAG v0.11.1
         GIT_SHALLOW TRUE
         SOURCE_SUBDIR do-not-build)
     FetchContent_MakeAvailable(tracy)
     add_library(op_tracy_headers INTERFACE)
     target_include_directories(op_tracy_headers SYSTEM INTERFACE
         "${tracy_SOURCE_DIR}/public")
     add_library(Tracy::TracyClient ALIAS op_tracy_headers)

     add_subdirectory(core)
     add_subdirectory(math)
     add_subdirectory(platform)
     add_subdirectory(graphics)
     add_subdirectory(engine)

     add_subdirectory(ui)
     add_subdirectory(tiles3d)
     add_subdirectory(app)
     # The web executable is `app` -> index.{html,js,wasm} in build/web;
     # serve.py serves that dir at the site root.
     return()
 endif()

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
 add_subdirectory(engine)
 add_subdirectory(ui)
 add_subdirectory(tiles3d)
 add_subdirectory(app)