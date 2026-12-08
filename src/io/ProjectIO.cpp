#include "io/ProjectIO.h"

#include "io/Base64.h"
#include "io/JsonUtil.h"
#include "io/Zlib.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace sm::io {

using nlohmann::json;

namespace {

constexpr int kMaxDimension = 8192;

json boxesToJson(const std::vector<Box>& boxes) {
    json arr = json::array();
    for (const Box& b : boxes) arr.push_back(boxToJson(b));
    return arr;
}

std::vector<Box> boxesFromJson(const json& j) {
    std::vector<Box> out;
    if (j.is_array())
        for (const json& b : j) out.push_back(boxFromJson(b));
    return out;
}

}  // namespace

json boxToJson(const Box& b) { return json{{"x", b.x}, {"y", b.y}, {"w", b.w}, {"h", b.h}}; }
Box boxFromJson(const json& j) {
    return Box{j.value("x", 0), j.value("y", 0), j.value("w", 0), j.value("h", 0)};
}

json tagToJson(const Tag& t) {
    return json{{"name", t.name}, {"from", t.from}, {"to", t.to}, {"direction", directionName(t.direction)}};
}

std::string serializeProject(const Sprite& s) {
    json root;
    root["format"] = "spritemaker";
    root["version"] = kProjectVersion;
    root["width"] = s.width();
    root["height"] = s.height();

    json palette = json::array();
    for (Rgba c : s.palette()) palette.push_back(toHex(c));
    root["palette"] = std::move(palette);

    json layers = json::array();
    for (int l = 0; l < s.layerCount(); ++l) {
        const Layer& layer = s.layer(l);
        layers.push_back({{"name", layer.name}, {"visible", layer.visible},
                          {"locked", layer.locked}, {"opacity", layer.opacity}});
    }
    root["layers"] = std::move(layers);

    json frames = json::array();
    for (int f = 0; f < s.frameCount(); ++f) {
        const Frame& fr = s.frame(f);
        frames.push_back({{"duration", fr.durationMs},
                          {"pivot", {{"x", fr.pivot.x}, {"y", fr.pivot.y}}},
                          {"hitboxes", boxesToJson(fr.hitboxes)},
                          {"hurtboxes", boxesToJson(fr.hurtboxes)}});
    }
    root["frames"] = std::move(frames);

    json tags = json::array();
    for (const Tag& t : s.tags()) tags.push_back(tagToJson(t));
    root["tags"] = std::move(tags);

    json cels = json::array();
    for (int l = 0; l < s.layerCount(); ++l) {
        for (int f = 0; f < s.frameCount(); ++f) {
            const Image& img = s.cel(l, f);
            if (img.isFullyTransparent()) continue;
            const auto* bytes = reinterpret_cast<const unsigned char*>(img.data());
            const auto packed = zlibCompress(bytes, img.pixelCount() * 4);
            cels.push_back({{"layer", l}, {"frame", f}, {"encoding", "zlib-rgba"},
                            {"data", base64Encode(packed.data(), packed.size())}});
        }
    }
    root["cels"] = std::move(cels);
    return root.dump(1, '\t');
}

std::optional<Sprite> parseProject(const std::string& text, std::string* error) {
    auto fail = [&](const std::string& msg) -> std::optional<Sprite> {
        if (error) *error = msg;
        return std::nullopt;
    };
    try {
        const json root = json::parse(text);
        if (root.value("format", "") != "spritemaker") return fail("Not a SpriteMaker project");
        if (root.value("version", 0) > kProjectVersion)
            return fail("Project was saved by a newer SpriteMaker version");

        const int w = root.at("width").get<int>();
        const int h = root.at("height").get<int>();
        if (w <= 0 || h <= 0 || w > kMaxDimension || h > kMaxDimension) return fail("Invalid canvas size");

        const json& layers = root.at("layers");
        const json& frames = root.at("frames");
        if (!layers.is_array() || layers.empty()) return fail("Project has no layers");
        if (!frames.is_array() || frames.empty()) return fail("Project has no frames");

        Sprite s(w, h);
        // Build the layer/frame grid, then fill in properties.
        for (std::size_t i = 1; i < layers.size(); ++i) s.addLayer(int(i) - 1, "");
        for (std::size_t i = 1; i < frames.size(); ++i) s.addFrame(int(i) - 1, false);

        for (std::size_t i = 0; i < layers.size(); ++i) {
            Layer& l = s.layer(int(i));
            l.name = layers[i].value("name", "Layer " + std::to_string(i + 1));
            l.visible = layers[i].value("visible", true);
            l.locked = layers[i].value("locked", false);
            l.opacity = std::uint8_t(std::clamp(layers[i].value("opacity", 255), 0, 255));
        }
        for (std::size_t i = 0; i < frames.size(); ++i) {
            Frame& f = s.frame(int(i));
            const json& jf = frames[i];
            f.durationMs = std::max(1, jf.value("duration", 100));
            if (jf.contains("pivot")) f.pivot = {jf["pivot"].value("x", 0), jf["pivot"].value("y", 0)};
            f.hitboxes = boxesFromJson(jf.value("hitboxes", json::array()));
            f.hurtboxes = boxesFromJson(jf.value("hurtboxes", json::array()));
        }

        s.palette().clear();
        for (const json& c : root.value("palette", json::array())) {
            Rgba color = 0;
            if (c.is_string() && fromHex(c.get<std::string>(), color)) s.palette().push_back(color);
        }

        for (const json& jt : root.value("tags", json::array())) {
            Tag t;
            t.name = jt.value("name", "tag");
            t.from = std::clamp(jt.value("from", 0), 0, s.frameCount() - 1);
            t.to = std::clamp(jt.value("to", 0), t.from, s.frameCount() - 1);
            directionFromName(jt.value("direction", "forward"), t.direction);
            s.tags().push_back(std::move(t));
        }

        std::vector<unsigned char> packed, raw;
        const std::size_t celBytes = std::size_t(w) * std::size_t(h) * 4;
        for (const json& jc : root.value("cels", json::array())) {
            const int l = jc.at("layer").get<int>();
            const int f = jc.at("frame").get<int>();
            if (l < 0 || l >= s.layerCount() || f < 0 || f >= s.frameCount())
                return fail("Cel refers to a missing layer or frame");
            if (jc.value("encoding", "") != "zlib-rgba") return fail("Unknown cel encoding");
            if (!base64Decode(jc.at("data").get<std::string>(), packed)) return fail("Corrupt cel data (base64)");
            if (!zlibDecompress(packed.data(), packed.size(), celBytes, raw)) return fail("Corrupt cel data (zlib)");
            std::memcpy(s.cel(l, f).data(), raw.data(), celBytes);
        }
        return s;
    } catch (const std::exception& e) {
        return fail(std::string("Invalid project file: ") + e.what());
    }
}

bool writeTextFile(const std::string& path, const std::string& text, std::string* error) {
    // Write to a temp file and rename, so a crash mid-save never destroys the old file.
    const std::filesystem::path target(path);
    std::filesystem::path tmp = target;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = "Cannot open for writing: " + path;
            return false;
        }
        out.write(text.data(), std::streamsize(text.size()));
        if (!out) {
            if (error) *error = "Write failed: " + path;
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, target, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        if (error) *error = "Cannot replace " + path;
        return false;
    }
    return true;
}

std::optional<std::string> readTextFile(const std::string& path, std::string* error) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    if (!in) {
        if (error) *error = "Cannot open: " + path;
        return std::nullopt;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool saveProject(const Sprite& sprite, const std::string& path, std::string* error) {
    return writeTextFile(path, serializeProject(sprite), error);
}

std::optional<Sprite> loadProject(const std::string& path, std::string* error) {
    auto text = readTextFile(path, error);
    if (!text) return std::nullopt;
    return parseProject(*text, error);
}

}  // namespace sm::io
