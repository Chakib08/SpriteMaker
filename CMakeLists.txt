cmake_minimum_required(VERSION 3.24)
project(SpriteMaker VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

option(SPRITEMAKER_BUILD_APP   "Build the GUI editor (needs SDL3 + Dear ImGui)" ON)
option(SPRITEMAKER_BUILD_TESTS "Build the core unit tests" ON)

include(cmake/Dependencies.cmake)

# Warnings for our own code only (third-party code is compiled in separate targets).
function(spritemaker_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wno-missing-field-initializers)
  endif()
endfunction()

# --------------------------------------------------------------------------
# Core: document model, drawing algorithms, undo, file formats. No GUI deps,
# so it can be unit-tested headless and reused by command-line tools.
# --------------------------------------------------------------------------
add_library(spritemaker_core STATIC
  src/core/Sprite.cpp
  src/core/Draw.cpp
  src/core/History.cpp
  src/core/Document.cpp
  src/io/Base64.cpp
  src/io/PngIO.cpp
  src/io/ProjectIO.cpp
  src/io/SheetIO.cpp
  src/io/PaletteIO.cpp
  src/io/StbImpl.cpp
)
target_include_directories(spritemaker_core PUBLIC src)
target_link_libraries(spritemaker_core PUBLIC nlohmann_json::nlohmann_json PRIVATE stb)
spritemaker_warnings(spritemaker_core)

# --------------------------------------------------------------------------
# GUI editor
# --------------------------------------------------------------------------
if(SPRITEMAKER_BUILD_APP)
  add_executable(spritemaker
    src/app/main.cpp
    src/app/App.cpp
    src/app/AppMenus.cpp
    src/app/Canvas.cpp
    src/app/Panels.cpp
    src/app/Timeline.cpp
    src/app/FileDialogs.cpp
    src/app/Texture.cpp
  )
  target_link_libraries(spritemaker PRIVATE spritemaker_core imgui SDL3::SDL3 stb)
  target_compile_definitions(spritemaker PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
  spritemaker_warnings(spritemaker)
  if(WIN32)
    set_target_properties(spritemaker PROPERTIES WIN32_EXECUTABLE ON)
  endif()
endif()

# --------------------------------------------------------------------------
# Tests
# --------------------------------------------------------------------------
if(SPRITEMAKER_BUILD_TESTS)
  enable_testing()
  add_executable(core_tests tests/core_tests.cpp)
  target_link_libraries(core_tests PRIVATE spritemaker_core)
  spritemaker_warnings(core_tests)
  add_test(NAME core_tests COMMAND core_tests)
endif()
