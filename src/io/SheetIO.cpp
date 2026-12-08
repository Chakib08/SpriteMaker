#include "io/SheetIO.h"

#include "io/JsonUtil.h"
#include "io/PngIO.h"
#include "io/ProjectIO.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <filesystem>

namespace sm::io {

using nlohmann::json;

SheetLayout computeSheetLayout(const Sprite& sprite, const SheetOptions& options) {
    SheetLayout L;
    const int n = sprite.frameCount();
    const int pad = std::max(0, options.padding);
    L.columns = options.columns > 0 ? std::min(options.columns, n)
                                    : std::max(1, int(std::ceil(std::sqrt(double(n)))));
    L.rows = (n + L.columns - 1) / L.columns;
    L.width = L.columns * sprite.width() + (L.columns - 1) * pad;
    L.height = L.rows * sprite.height() + (L.rows - 1) * pad;
    for (int i = 0; i < n; ++i)
        L.origins.push_back({(i % L.columns) * (sprite.width() + pad), (i / L.columns) * (sprite.height() + pad)});
    return L;
}

Image renderSheet(const Sprite& sprite, const SheetLayout& layout) {
    Image sheet(layout.width, layout.height);
    Image frame;
    for (int f = 0; f < sprite.frameCount(); ++f) {
        sprite.flattenInto(f, frame);
        const Point o = layout.origins[std::size_t(f)];
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x)
                sheet.set(o.x + x, o.y + y, frame.get(x, y));
    }
    return sheet;
}

std::string sheetJson(const Sprite& sprite, const SheetLayout& layout, const std::string& imageName) {
    json root;
    root["image"] = imageName;
    root["frameWidth"] = sprite.width();
    root["frameHeight"] = sprite.height();
    root["sheetWidth"] = layout.width;
    root["sheetHeight"] = layout.height;
    json frames = json::array();
    for (int f = 0; f < sprite.frameCount(); ++f) {
        const Frame& fr = sprite.frame(f);
        const Point o = layout.origins[std::size_t(f)];
        json hit = json::array(), hurt = json::array();
        for (const Box& b : fr.hitboxes) hit.push_back(boxToJson(b));
        for (const Box& b : fr.hurtboxes) hurt.push_back(boxToJson(b));
        frames.push_back({{"x", o.x}, {"y", o.y}, {"w", sprite.width()}, {"h", sprite.height()},
                          {"duration", fr.durationMs},
                          {"pivot", {{"x", fr.pivot.x}, {"y", fr.pivot.y}}},
                          {"hitboxes", std::move(hit)}, {"hurtboxes", std::move(hurt)}});
    }
    root["frames"] = std::move(frames);
    json tags = json::array();
    for (const Tag& t : sprite.tags()) tags.push_back(tagToJson(t));
    root["tags"] = std::move(tags);
    return root.dump(2);
}

bool exportSheet(const Sprite& sprite, const std::string& pngPath, const SheetOptions& options,
                 std::string* error) {
    const SheetLayout layout = computeSheetLayout(sprite, options);
    if (!savePng(renderSheet(sprite, layout), pngPath, error)) return false;
    std::filesystem::path jsonPath(pngPath);
    const std::string imageName = jsonPath.filename().string();
    jsonPath.replace_extension(".json");
    return writeTextFile(jsonPath.string(), sheetJson(sprite, layout, imageName), error);
}

std::optional<Sprite> spriteFromSheet(const Image& sheet, int fw, int fh, std::string* error) {
    if (fw <= 0 || fh <= 0 || fw > sheet.width() || fh > sheet.height()) {
        if (error) *error = "Frame size must be positive and fit inside the image";
        return std::nullopt;
    }
    const int cols = sheet.width() / fw;
    const int rows = sheet.height() / fh;

    std::vector<Image> cells;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            Image cell(fw, fh);
            for (int y = 0; y < fh; ++y)
                for (int x = 0; x < fw; ++x)
                    cell.set(x, y, sheet.get(c * fw + x, r * fh + y));
            cells.push_back(std::move(cell));
        }
    }
    while (cells.size() > 1 && cells.back().isFullyTransparent()) cells.pop_back();

    Sprite s(fw, fh);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (i > 0) s.addFrame(int(i) - 1, false);
        s.cel(0, int(i)) = std::move(cells[i]);
    }
    return s;
}

}  // namespace sm::io
