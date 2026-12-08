#pragma once

#include "core/Image.h"

#include <optional>
#include <string>

namespace sm::io {

// Loads PNG (also GIF first frame, BMP, TGA) as RGBA.
std::optional<Image> loadImage(const std::string& path, std::string* error = nullptr);
bool savePng(const Image& image, const std::string& path, std::string* error = nullptr);

}  // namespace sm::io
