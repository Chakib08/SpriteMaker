#pragma once

#include "core/Sprite.h"

#include <optional>
#include <string>
#include <vector>

namespace sm::io {

// ---- Export: flattened frames packed into one PNG + a JSON description ----
//
// JSON layout (all coordinates in pixels; boxes and pivot are frame-local):
// {
//   "image": "ryu.png", "frameWidth": 64, "frameHeight": 64,
//   "frames": [ { "x":0, "y":0, "w":64, "h":64, "duration":100,
//                 "pivot":{"x":32,"y":63},
//                 "hitboxes":[{"x":..,"y":..,"w":..,"h":..}], "hurtboxes":[...] }, ... ],
//   "tags": [ { "name":"idle", "from":0, "to":3, "direction":"forward" } ]
// }

struct SheetOptions {
    int columns = 0;   // 0 = automatic (roughly square sheet)
    int padding = 0;   // transparent pixels between frames (helps avoid texture bleeding)
};

struct SheetLayout {
    int columns = 1;
    int rows = 1;
    int width = 0;
    int height = 0;
    std::vector<Point> origins;  // top-left of each frame in the sheet
};

SheetLayout computeSheetLayout(const Sprite& sprite, const SheetOptions& options);
Image renderSheet(const Sprite& sprite, const SheetLayout& layout);
std::string sheetJson(const Sprite& sprite, const SheetLayout& layout, const std::string& imageName);

// Writes `pngPath` and the JSON next to it (same name, .json extension).
bool exportSheet(const Sprite& sprite, const std::string& pngPath, const SheetOptions& options,
                 std::string* error = nullptr);

// ---- Import: split a sheet image into a new sprite, one frame per cell ----
// Cells are read row by row. Trailing fully transparent cells are dropped.
std::optional<Sprite> spriteFromSheet(const Image& sheet, int frameWidth, int frameHeight,
                                      std::string* error = nullptr);

}  // namespace sm::io
