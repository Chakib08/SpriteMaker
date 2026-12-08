#include "core/Sprite.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace sm {

// ---------------------------------------------------------------- Color hex

std::string toHex(Rgba c) {
    char buf[10];
    std::snprintf(buf, sizeof buf, "#%02x%02x%02x%02x", red(c), green(c), blue(c), alpha(c));
    return buf;
}

bool fromHex(std::string_view text, Rgba& out) {
    if (!text.empty() && text.front() == '#') text.remove_prefix(1);
    if (text.size() != 6 && text.size() != 8) return false;
    std::uint8_t bytes[4] = {0, 0, 0, 255};
    for (std::size_t i = 0; i < text.size() / 2; ++i) {
        int value = 0;
        for (int k = 0; k < 2; ++k) {
            const char ch = text[i * 2 + std::size_t(k)];
            int digit;
            if (ch >= '0' && ch <= '9') digit = ch - '0';
            else if (ch >= 'a' && ch <= 'f') digit = ch - 'a' + 10;
            else if (ch >= 'A' && ch <= 'F') digit = ch - 'A' + 10;
            else return false;
            value = value * 16 + digit;
        }
        bytes[i] = std::uint8_t(value);
    }
    out = makeRgba(bytes[0], bytes[1], bytes[2], bytes[3]);
    return true;
}

// ---------------------------------------------------------------- Direction

const char* directionName(Direction d) {
    switch (d) {
        case Direction::Forward: return "forward";
        case Direction::Reverse: return "reverse";
        case Direction::PingPong: return "pingpong";
    }
    return "forward";
}

bool directionFromName(const std::string& s, Direction& out) {
    if (s == "forward") { out = Direction::Forward; return true; }
    if (s == "reverse") { out = Direction::Reverse; return true; }
    if (s == "pingpong") { out = Direction::PingPong; return true; }
    return false;
}

// ---------------------------------------------------------------- Palette

std::vector<Rgba> defaultPalette() {
    // A general-purpose 32-colour palette leaning towards character work:
    // greyscale, skin ramp, warm cloth/fire ramp, cool energy ramp, greens, purples.
    static const char* const kHex[] = {
        "000000", "1b1b24", "3a3a4a", "65657a", "9a9aae", "d0d0dc", "ffffff", "5a3424",
        "8a5236", "c27c52", "eab08a", "ffd9bd", "6b1520", "b0242c", "e84a2a", "ff8a1e",
        "ffc43a", "fff27a", "12306b", "1f5fc2", "3aa0ff", "8ad8ff", "d6f6ff", "134a2c",
        "2a8a3e", "6ad04a", "c4f07a", "3a1f5c", "6e3aa8", "b06ae0", "ff8ad8", "7a6a4a",
    };
    std::vector<Rgba> out;
    for (const char* hex : kHex) {
        Rgba c = 0;
        fromHex(hex, c);
        out.push_back(c);
    }
    return out;
}

// ---------------------------------------------------------------- Sprite

Sprite::Sprite(int width, int height) : w_(width), h_(height) {
    if (width <= 0 || height <= 0) throw std::invalid_argument("sprite size must be positive");
    layers_.push_back(Layer{"Layer 1"});
    Frame f;
    f.pivot = {width / 2, height - 1};  // bottom-centre: a sensible default for characters
    frames_.push_back(f);
    cels_.push_back({Image(width, height)});
    palette_ = defaultPalette();
}

int Sprite::addLayer(int below, std::string name) {
    const int index = std::clamp(below + 1, 0, layerCount());
    layers_.insert(layers_.begin() + index, Layer{std::move(name)});
    cels_.insert(cels_.begin() + index, std::vector<Image>(frames_.size(), Image(w_, h_)));
    return index;
}

void Sprite::removeLayer(int index) {
    if (layerCount() <= 1 || index < 0 || index >= layerCount()) return;
    layers_.erase(layers_.begin() + index);
    cels_.erase(cels_.begin() + index);
}

void Sprite::moveLayer(int from, int to) {
    if (from < 0 || from >= layerCount()) return;
    to = std::clamp(to, 0, layerCount() - 1);
    if (from == to) return;
    Layer l = std::move(layers_[std::size_t(from)]);
    auto c = std::move(cels_[std::size_t(from)]);
    layers_.erase(layers_.begin() + from);
    cels_.erase(cels_.begin() + from);
    layers_.insert(layers_.begin() + to, std::move(l));
    cels_.insert(cels_.begin() + to, std::move(c));
}

int Sprite::addFrame(int after, bool duplicate) {
    const int index = std::clamp(after + 1, 0, frameCount());
    const int source = std::clamp(after, 0, frameCount() - 1);
    Frame f = duplicate ? frames_[std::size_t(source)] : Frame{};
    if (!duplicate) {
        f.durationMs = frames_[std::size_t(source)].durationMs;
        f.pivot = frames_[std::size_t(source)].pivot;
    }
    frames_.insert(frames_.begin() + index, std::move(f));
    for (auto& row : cels_) {
        Image img = duplicate ? row[std::size_t(source)] : Image(w_, h_);
        row.insert(row.begin() + index, std::move(img));
    }
    for (Tag& t : tags_) {
        if (t.from >= index) ++t.from;
        if (t.to >= index) ++t.to;
    }
    return index;
}

void Sprite::removeFrame(int index) {
    if (frameCount() <= 1 || index < 0 || index >= frameCount()) return;
    frames_.erase(frames_.begin() + index);
    for (auto& row : cels_) row.erase(row.begin() + index);
    for (Tag& t : tags_) {
        if (t.from > index) --t.from;
        if (t.to >= index) --t.to;
    }
    std::erase_if(tags_, [](const Tag& t) { return t.to < t.from || t.to < 0; });
}

void Sprite::moveFrame(int from, int to) {
    if (from < 0 || from >= frameCount()) return;
    to = std::clamp(to, 0, frameCount() - 1);
    if (from == to) return;
    Frame f = std::move(frames_[std::size_t(from)]);
    frames_.erase(frames_.begin() + from);
    frames_.insert(frames_.begin() + to, std::move(f));
    for (auto& row : cels_) {
        Image img = std::move(row[std::size_t(from)]);
        row.erase(row.begin() + from);
        row.insert(row.begin() + to, std::move(img));
    }
}

void Sprite::resizeCanvas(int newWidth, int newHeight, int offsetX, int offsetY) {
    if (newWidth <= 0 || newHeight <= 0) return;
    for (auto& row : cels_) {
        for (Image& img : row) {
            Image out(newWidth, newHeight);
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    out.setClipped(x + offsetX, y + offsetY, img.get(x, y));
            img = std::move(out);
        }
    }
    for (Frame& f : frames_) {
        f.pivot.x += offsetX;
        f.pivot.y += offsetY;
        for (Box& b : f.hitboxes) { b.x += offsetX; b.y += offsetY; }
        for (Box& b : f.hurtboxes) { b.x += offsetX; b.y += offsetY; }
    }
    w_ = newWidth;
    h_ = newHeight;
}

Image Sprite::flatten(int frame) const {
    Image out;
    flattenInto(frame, out);
    return out;
}

void Sprite::flattenInto(int frame, Image& out) const {
    if (out.width() != w_ || out.height() != h_) out = Image(w_, h_);
    else out.fill(kTransparent);
    Rgba* dst = out.data();
    const std::size_t n = out.pixelCount();
    for (int l = 0; l < layerCount(); ++l) {
        const Layer& layer = layers_[std::size_t(l)];
        if (!layer.visible || layer.opacity == 0) continue;
        const Rgba* src = cel(l, frame).data();
        if (layer.opacity == 255) {
            for (std::size_t i = 0; i < n; ++i)
                if (alpha(src[i]) != 0) dst[i] = blendOver(dst[i], src[i]);
        } else {
            for (std::size_t i = 0; i < n; ++i) {
                const unsigned a = alpha(src[i]);
                if (a == 0) continue;
                dst[i] = blendOver(dst[i], withAlpha(src[i], std::uint8_t((a * layer.opacity + 127) / 255)));
            }
        }
    }
}

std::string Sprite::uniqueLayerName() const {
    for (int n = layerCount() + 1;; ++n) {
        std::string name = "Layer " + std::to_string(n);
        if (std::none_of(layers_.begin(), layers_.end(), [&](const Layer& l) { return l.name == name; }))
            return name;
    }
}

}  // namespace sm
