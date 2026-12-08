#pragma once

#include "core/Color.h"

#include <optional>
#include <string>
#include <vector>

namespace sm::io {

// .hex palettes: one "rrggbb" per line (the format Lospec and most pixel-art
// tools use). Alpha is not stored; loaded colours are opaque.
std::optional<std::vector<Rgba>> loadHexPalette(const std::string& path, std::string* error = nullptr);
bool saveHexPalette(const std::vector<Rgba>& palette, const std::string& path, std::string* error = nullptr);

}  // namespace sm::io
