#include "io/PngIO.h"

#include <stb_image.h>
#include <stb_image_write.h>

#include <cstring>

namespace sm::io {

std::optional<Image> loadImage(const std::string& path, std::string* error) {
    int w = 0, h = 0, channels = 0;
    stbi_uc* pixels = stbi_load(path.c_str(), &w, &h, &channels, 4);
    if (!pixels) {
        if (error) *error = std::string("Cannot load image: ") + stbi_failure_reason();
        return std::nullopt;
    }
    Image img(w, h);
    std::memcpy(img.data(), pixels, std::size_t(w) * std::size_t(h) * 4);
    stbi_image_free(pixels);
    return img;
}

bool savePng(const Image& image, const std::string& path, std::string* error) {
    if (image.empty()) {
        if (error) *error = "Image is empty";
        return false;
    }
    if (!stbi_write_png(path.c_str(), image.width(), image.height(), 4, image.data(), image.width() * 4)) {
        if (error) *error = "Cannot write PNG: " + path;
        return false;
    }
    return true;
}

}  // namespace sm::io
