#!/usr/bin/env bash
# SpriteMaker setup: installs system requirements, configures, builds and tests.
#
#   ./setup.sh             install packages (asks for sudo), build Release, run tests
#   ./setup.sh --no-deps   skip package installation, just build
#   ./setup.sh --debug     Debug build instead of Release
#   ./setup.sh --dry-run   only print the package install command
#   ./setup.sh --clean     delete the build directory first
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$ROOT/build"
BUILD_TYPE=Release
INSTALL_DEPS=1
DRY_RUN=0
CLEAN=0

for arg in "$@"; do
  case "$arg" in
    --no-deps) INSTALL_DEPS=0 ;;
    --debug)   BUILD_TYPE=Debug ;;
    --dry-run) DRY_RUN=1 ;;
    --clean)   CLEAN=1 ;;
    -h|--help) sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "Unknown option: $arg (see --help)" >&2; exit 2 ;;
  esac
done

info() { printf '\033[1;34m==>\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33mwarning:\033[0m %s\n' "$*" >&2; }
die()  { printf '\033[1;31merror:\033[0m %s\n' "$*" >&2; exit 1; }

# ---------------------------------------------------------------- packages
install_deps() {
  local cmd=()
  if command -v apt-get >/dev/null 2>&1; then
    cmd=(apt-get install -y
      build-essential cmake ninja-build git pkg-config
      libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev
      libxfixes-dev libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols
      libegl1-mesa-dev libgl1-mesa-dev libdecor-0-dev libdbus-1-dev zenity)
  elif command -v dnf >/dev/null 2>&1; then
    cmd=(dnf install -y
      gcc-c++ cmake ninja-build git pkgconf-pkg-config
      libX11-devel libXext-devel libXrandr-devel libXcursor-devel libXi-devel
      libXScrnSaver-devel libXfixes-devel libXtst-devel libxkbcommon-devel wayland-devel
      wayland-protocols-devel mesa-libEGL-devel mesa-libGL-devel libdecor-devel dbus-devel zenity)
  elif command -v pacman >/dev/null 2>&1; then
    cmd=(pacman -S --needed --noconfirm
      base-devel cmake ninja git pkgconf
      libx11 libxext libxrandr libxcursor libxi libxss libxfixes libxtst libxkbcommon
      wayland wayland-protocols mesa libdecor dbus zenity)
  elif command -v zypper >/dev/null 2>&1; then
    cmd=(zypper install -y
      gcc-c++ cmake ninja git pkgconf
      libX11-devel libXext-devel libXrandr-devel libXcursor-devel libXi-devel
      libXss-devel libXfixes-devel libXtst-devel libxkbcommon-devel wayland-devel
      wayland-protocols-devel Mesa-libEGL-devel Mesa-libGL-devel libdecor-devel dbus-1-devel zenity)
  else
    warn "Unknown package manager. Install a C++20 compiler, CMake >= 3.24, Ninja, git"
    warn "and the X11/Wayland development headers yourself, then run: ./setup.sh --no-deps"
    return 0
  fi

  local sudo=()
  [[ $EUID -ne 0 ]] && sudo=(sudo)
  if [[ $DRY_RUN -eq 1 ]]; then
    echo "${sudo[*]} ${cmd[*]}"
    return 0
  fi
  info "Installing system packages (${cmd[0]})"
  if [[ ${cmd[0]} == apt-get ]]; then "${sudo[@]}" apt-get update; fi
  "${sudo[@]}" "${cmd[@]}"
}

if [[ $INSTALL_DEPS -eq 1 ]]; then
  if [[ "$(uname -s)" == Linux ]]; then
    install_deps
  else
    info "Not on Linux: skipping system packages (SDL3 needs nothing extra on macOS/Windows)"
  fi
fi
[[ $DRY_RUN -eq 1 ]] && exit 0

# ---------------------------------------------------------------- tool checks
command -v cmake >/dev/null 2>&1 || die "cmake not found"
command -v git   >/dev/null 2>&1 || die "git not found (needed to fetch SDL3 and Dear ImGui)"
cmake_version="$(cmake --version | head -n1 | awk '{print $3}')"
if [[ "$(printf '%s\n3.24\n' "$cmake_version" | sort -V | head -n1)" != "3.24" ]]; then
  die "CMake $cmake_version is too old (need >= 3.24). Try: pip install --user cmake"
fi
GENERATOR=()
command -v ninja >/dev/null 2>&1 && GENERATOR=(-G Ninja)

# ---------------------------------------------------------------- configure
# A build configured before the X11/Wayland headers existed has a headless SDL
# (and cached "headers not found" results), so it must be redone from scratch.
if [[ -f "$BUILD_DIR/CMakeCache.txt" ]] && grep -q '^SDL_UNIX_CONSOLE_BUILD:BOOL=ON' "$BUILD_DIR/CMakeCache.txt"; then
  if [[ -f /usr/include/X11/Xlib.h || -f /usr/include/wayland-client.h ]]; then
    info "Windowing headers are now installed: rebuilding SDL with window support"
    CLEAN=1
  fi
fi
if [[ $CLEAN -eq 1 && -d "$BUILD_DIR" ]]; then
  info "Removing $BUILD_DIR"
  rm -rf "$BUILD_DIR"
fi

info "Configuring ($BUILD_TYPE) - the first run downloads SDL3, Dear ImGui, stb and json"
cmake -S "$ROOT" -B "$BUILD_DIR" "${GENERATOR[@]}" -DCMAKE_BUILD_TYPE="$BUILD_TYPE"

info "Building"
cmake --build "$BUILD_DIR" --parallel

info "Running tests"
ctest --test-dir "$BUILD_DIR" --output-on-failure

if grep -q '^SDL_UNIX_CONSOLE_BUILD:BOOL=ON' "$BUILD_DIR/CMakeCache.txt"; then
  warn "SDL was built WITHOUT window support (X11/Wayland headers missing)."
  warn "The editor can only run headless. Run ./setup.sh (without --no-deps) to fix."
else
  info "Done. Launch the editor with: ./run.sh   (or ./run.sh --demo)"
fi
