#!/usr/bin/env bash
# Launch SpriteMaker in one command. Builds first if needed (running ./setup.sh
# on the very first launch), then starts the editor. Arguments are passed on:
#
#   ./run.sh                 empty sprite
#   ./run.sh --demo          demo fighter with animations and hitboxes
#   ./run.sh hero.smk        open a project (or a .png)
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$ROOT/build"
APP="$BUILD_DIR/spritemaker"

die() { printf '\033[1;31merror:\033[0m %s\n' "$*" >&2; exit 1; }

if [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
  echo "First launch: installing requirements and building (one time only)..."
  "$ROOT/setup.sh"
elif grep -q '^SDL_UNIX_CONSOLE_BUILD:BOOL=ON' "$BUILD_DIR/CMakeCache.txt" && [[ -z "${SDL_VIDEO_DRIVER:-}" ]]; then
  echo "The current build has no window support; installing requirements and rebuilding..."
  "$ROOT/setup.sh"
else
  # Incremental rebuild: a no-op when nothing changed, picks up your code edits otherwise.
  cmake --build "$BUILD_DIR" --parallel --target spritemaker >/dev/null || die "build failed: run cmake --build build to see the errors"
fi

[[ -x "$APP" ]] || die "$APP was not built"

if [[ "$(uname -s)" == Linux && -z "${DISPLAY:-}" && -z "${WAYLAND_DISPLAY:-}" && -z "${SDL_VIDEO_DRIVER:-}" ]]; then
  die "No graphical session found (DISPLAY/WAYLAND_DISPLAY unset). Run this from a terminal on your desktop, or over 'ssh -X'."
fi

exec "$APP" "$@"
