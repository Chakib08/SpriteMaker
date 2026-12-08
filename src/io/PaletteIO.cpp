#include "io/PaletteIO.h"

#include "io/ProjectIO.h"

#include <sstream>

namespace sm::io {

std::optional<std::vector<Rgba>> loadHexPalette(const std::string& path, std::string* error) {
    auto text = readTextFile(path, error);
    if (!text) return std::nullopt;
    std::vector<Rgba> out;
    std::istringstream in(*text);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line.front() == ';') continue;
        Rgba c = 0;
        if (line.size() > 7 || !fromHex(line, c)) {
            if (error) *error = "Not a .hex palette (bad line: " + line + ")";
            return std::nullopt;
        }
        out.push_back(withAlpha(c, 255));
    }
    if (out.empty()) {
        if (error) *error = "Palette file has no colours";
        return std::nullopt;
    }
    return out;
}

bool saveHexPalette(const std::vector<Rgba>& palette, const std::string& path, std::string* error) {
    std::string text;
    for (Rgba c : palette) text += toHex(c).substr(1, 6) + "\n";
    return writeTextFile(path, text, error);
}

}  // namespace sm::io
