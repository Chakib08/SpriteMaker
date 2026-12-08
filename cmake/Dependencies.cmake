# All third-party dependencies are pinned and fetched at configure time, so a
# fresh clone builds with nothing but a compiler, CMake and (on Linux) the
# windowing-system development headers.

include(FetchContent)
set(FETCHCONTENT_QUIET ON)

# ---- nlohmann/json (project + sprite-sheet metadata) -----------------------
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# ---- stb (PNG read/write) ---------------------------------------------------
FetchContent_Declare(stb
  URL https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(stb)
add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_SOURCE_DIR})

if(NOT SPRITEMAKER_BUILD_APP)
  return()
endif()

# ---- SDL3 (window, input, 2D renderer, native file dialogs) -----------------
find_package(SDL3 3.2 CONFIG QUIET)
if(SDL3_FOUND)
  message(STATUS "Using system SDL3 ${SDL3_VERSION}")
else()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(CheckIncludeFile)
    check_include_file("X11/Xlib.h" SPRITEMAKER_HAVE_X11)
    check_include_file("wayland-client.h" SPRITEMAKER_HAVE_WAYLAND)
    if(NOT SPRITEMAKER_HAVE_X11 AND NOT SPRITEMAKER_HAVE_WAYLAND)
      message(WARNING
        "Neither X11 nor Wayland development headers were found. SDL3 will be "
        "built WITHOUT a real video backend and the editor can only run "
        "headless (SDL_VIDEO_DRIVER=offscreen). On Debian/Ubuntu install:\n"
        "  sudo apt install libx11-dev libxext-dev libxrandr-dev libxcursor-dev "
        "libxi-dev libxss-dev libxfixes-dev libxtst-dev libxkbcommon-dev libwayland-dev "
        "wayland-protocols libegl1-mesa-dev libgl1-mesa-dev libdecor-0-dev libdbus-1-dev\n"
        "then delete the build directory and configure again.")
      # Let SDL build anyway (headless) so the code can still be compiled and tested.
      set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
    endif()
  endif()

  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  # Not used by the editor (XTest fakes input events); turning it off removes a build dependency.
  set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.4.22
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
  )
  FetchContent_MakeAvailable(SDL3)
endif()

# ---- Dear ImGui, docking branch ---------------------------------------------
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        v1.93.1-docking
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
)
target_include_directories(imgui SYSTEM PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
  ${imgui_SOURCE_DIR}/misc/cpp
)
target_link_libraries(imgui PUBLIC SDL3::SDL3)
