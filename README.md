# SpriteMaker

A pixel-art sprite and animation editor for 2D action and fighting games, in the
spirit of Aseprite. Beyond drawing, it stores the **game data** each frame needs:
frame durations, pivot/anchor points, **hitboxes** and **hurtboxes**, and named
animation tags. It exports all of that next to a sprite sheet so your engine can
load it directly.

Stack: **C++20 · SDL3 (window, input, 2D renderer, file dialogs) · Dear ImGui (docking branch) · stb_image · nlohmann/json · CMake**

![SpriteMaker with the demo sprite](docs/screenshot.png)

## Features

- Dockable panels: Canvas, Tools, Color, Palette, Preview, Properties, Timeline.
  Drag panels to rearrange them; *View → Reset Panel Layout* restores the default.
- Tools: pencil, eraser, flood fill (contiguous or global), eyedropper, line,
  rectangle, ellipse (filled with Ctrl, 1:1 with Shift), brush size 1–32.
- Layers: visibility, lock, opacity, reorder. Frames: add, duplicate, delete, reorder.
- Timeline grid of layers × frames, a row showing tags, onion skin, playback that
  follows tag direction (forward / reverse / ping-pong).
- Per-frame game data: duration (ms), pivot, any number of hitboxes and hurtboxes.
  Draw them with the H / J / P tools, then fine-tune the numbers in Properties.
- Undo/redo for everything (strokes, structure, boxes, palette, tags).
- Palette: edit swatches, add/remove, load/save Lospec-style `.hex` files.
- Zoom (mouse wheel, at the cursor), pan (middle drag or Space + drag), pixel grid.
- Files:
  - `.smk` project: JSON, with cels stored as zlib-compressed, base64 RGBA.
  - Open PNG/GIF/BMP/TGA. Wide strips and grids can be split into frames.
  - Import an image as a new layer (for reference or tracing).
  - Export the current frame as PNG.
  - Export a sprite sheet: PNG plus a `.json` with frame rects, durations,
    pivots, boxes and tags.
  - Drag and drop files onto the window.

## Quick start

```bash
./run.sh            # first launch: installs requirements (asks for sudo), builds, then opens the editor
./run.sh --demo     # open the demo fighter
./run.sh hero.smk   # open a project or image
```

`./setup.sh` does only the install-and-build step. Options: `--no-deps`,
`--debug`, `--clean`, `--dry-run` (prints the package command without running it).
It supports apt (Debian/Ubuntu), dnf (Fedora), pacman (Arch) and zypper (openSUSE).
After the first launch, `run.sh` only recompiles files you have changed.

## Build manually

Requirements: CMake ≥ 3.24, a C++20 compiler (GCC 11+, Clang 14+, MSVC 2022),
Ninja (optional), and an internet connection the first time (dependencies are
fetched and pinned by `cmake/Dependencies.cmake`).

**Linux** also needs the windowing headers so SDL3 can open a window:

```bash
sudo apt install build-essential cmake ninja-build git \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev \
  libxfixes-dev libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols \
  libegl1-mesa-dev libgl1-mesa-dev libdecor-0-dev libdbus-1-dev
```

Without them the build still succeeds, but SDL is built headless and can only
run with `SDL_VIDEO_DRIVER=offscreen`; CMake prints a warning. After installing
them, delete `build/` and configure again.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/spritemaker            # or: ./build/spritemaker --demo
ctest --test-dir build         # core unit tests (no display needed)
```

If SDL3 is already installed system-wide, CMake uses that copy instead of
building its own.

### Command line

```
spritemaker [file.smk | image.png] [--demo] [--screenshot out.png [--frames N] [--size WxH]]
```

`--screenshot` renders a few frames, saves the window to a PNG and exits. It
works headless (`SDL_VIDEO_DRIVER=offscreen SDL_RENDER_DRIVER=software`), which
makes it useful for CI and for checking UI changes.

Native file dialogs use the desktop portal or zenity on Linux. If neither is
available, an in-app path prompt is shown instead. Set
`SPRITEMAKER_NO_NATIVE_DIALOGS=1` to always use the prompt.

## Keyboard shortcuts

| Keys | Action |
|---|---|
| B E G I | Pencil, Eraser, Fill, Eyedropper |
| L U O | Line, Rectangle, Ellipse |
| H J P | Hitbox, Hurtbox, Pivot |
| Right mouse | Draw with the secondary colour |
| Alt + click | Pick a colour with any drawing tool |
| X | Swap primary / secondary colour |
| [ ] | Brush size |
| Wheel, + / − | Zoom · Ctrl+0 fits the canvas to the window |
| Middle drag, Space + drag | Pan |
| ← → or , . | Previous / next frame |
| ↑ ↓ | Layer above / below |
| Enter | Play / stop |
| Alt+N / Alt+B / Shift+N | Duplicate frame / new empty frame / new layer |
| Ctrl+Z, Ctrl+Y (Ctrl+Shift+Z) | Undo, redo |
| Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S | New, open, save, save as |
| Ctrl+E | Export sprite sheet |
| Ctrl+G | Toggle pixel grid |
| Esc | Cancel the current stroke |

## Sprite sheet JSON

```json
{
  "image": "fighter.png", "frameWidth": 64, "frameHeight": 64,
  "sheetWidth": 192, "sheetHeight": 128,
  "frames": [
    { "x": 0, "y": 0, "w": 64, "h": 64, "duration": 80,
      "pivot": { "x": 26, "y": 59 },
      "hitboxes":  [ { "x": 49, "y": 26, "w": 7,  "h": 9  } ],
      "hurtboxes": [ { "x": 18, "y": 8,  "w": 17, "h": 52 } ] }
  ],
  "tags": [ { "name": "punch", "from": 2, "to": 4, "direction": "forward" } ]
}
```

Box and pivot coordinates are local to the frame, in pixels, with the origin at
the top left. Frame indices in `tags` start at 0.

## Code layout

```
src/core/   Sprite model (layers × frames of cels, frame data, tags, palette),
            drawing algorithms, undo history, Document (sprite + history + path).
            No GUI dependencies.
src/io/     .smk projects, PNG, sprite sheets, .hex palettes.
src/app/    The editor: App (actions, shortcuts, layout), Canvas (view + tools),
            Panels, Timeline, FileDialogs, Texture.
tests/      Unit tests for core and io.
```

Undo design: each brush stroke stores one cel's previous pixels. Structural
edits (layers, frames, boxes, tags, palette, canvas size) snapshot the whole
sprite, which is cheap at sprite sizes and keeps every operation correct.
Undo and redo both swap the stored state with the current one.

## Roadmap ideas

- Selection, copy/paste, move tool; mirror drawing
- Indexed-colour mode with palette swaps (alternate colour schemes per character)
- Linked cels, per-layer blend modes
- Export trimmed or packed atlases; GIF export
- Lua scripting for batch export
- Hitbox types and damage values as custom per-box properties
