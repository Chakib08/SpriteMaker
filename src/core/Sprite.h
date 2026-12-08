#pragma once

#include "core/Image.h"

#include <string>
#include <vector>

namespace sm {

struct Point {
    int x = 0;
    int y = 0;
    bool operator==(const Point&) const = default;
};

// Axis-aligned box in sprite pixel coordinates (frame-local).
struct Box {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    bool operator==(const Box&) const = default;
};

struct Layer {
    std::string name;
    bool visible = true;
    bool locked = false;
    std::uint8_t opacity = 255;
    bool operator==(const Layer&) const = default;
};

// Per-frame game data. This is what turns a drawing into a fighting/action
// game asset: how long the frame shows, where the character's feet are, and
// which areas deal or receive damage.
struct Frame {
    int durationMs = 100;
    Point pivot;                  // anchor point the engine aligns to the entity position
    std::vector<Box> hitboxes;    // areas that deal damage
    std::vector<Box> hurtboxes;   // areas that can be hit
    bool operator==(const Frame&) const = default;
};

enum class Direction { Forward, Reverse, PingPong };

// Named frame range, e.g. "idle" 0..3, "ki_blast" 4..9.
struct Tag {
    std::string name;
    int from = 0;
    int to = 0;
    Direction direction = Direction::Forward;
    bool operator==(const Tag&) const = default;
};

const char* directionName(Direction d);
bool directionFromName(const std::string& s, Direction& out);

std::vector<Rgba> defaultPalette();

// The full content of a sprite: canvas size, layers x frames grid of cels,
// per-frame metadata, palette and animation tags. Layer 0 is the bottom one.
class Sprite {
public:
    Sprite() = default;
    Sprite(int width, int height);

    int width() const { return w_; }
    int height() const { return h_; }
    int layerCount() const { return int(layers_.size()); }
    int frameCount() const { return int(frames_.size()); }

    Layer& layer(int i) { return layers_.at(std::size_t(i)); }
    const Layer& layer(int i) const { return layers_.at(std::size_t(i)); }
    Frame& frame(int i) { return frames_.at(std::size_t(i)); }
    const Frame& frame(int i) const { return frames_.at(std::size_t(i)); }
    Image& cel(int layer, int frame) { return cels_.at(std::size_t(layer)).at(std::size_t(frame)); }
    const Image& cel(int layer, int frame) const { return cels_.at(std::size_t(layer)).at(std::size_t(frame)); }

    std::vector<Rgba>& palette() { return palette_; }
    const std::vector<Rgba>& palette() const { return palette_; }
    std::vector<Tag>& tags() { return tags_; }
    const std::vector<Tag>& tags() const { return tags_; }

    // Inserts a new empty layer directly above `below` (-1 = at the bottom). Returns its index.
    int addLayer(int below, std::string name);
    void removeLayer(int index);           // keeps at least one layer
    void moveLayer(int from, int to);

    // Inserts a frame after `after`. When `duplicate`, copies pixels and metadata. Returns its index.
    int addFrame(int after, bool duplicate);
    void removeFrame(int index);           // keeps at least one frame
    void moveFrame(int from, int to);

    // Changes the canvas size; existing pixels/boxes are shifted by (offsetX, offsetY).
    void resizeCanvas(int newWidth, int newHeight, int offsetX, int offsetY);

    // Composites all visible layers of a frame (respecting layer opacity).
    Image flatten(int frame) const;
    void flattenInto(int frame, Image& out) const;

    std::string uniqueLayerName() const;

    bool operator==(const Sprite&) const = default;

private:
    int w_ = 0;
    int h_ = 0;
    std::vector<Layer> layers_;
    std::vector<Frame> frames_;
    std::vector<std::vector<Image>> cels_;  // [layer][frame]
    std::vector<Rgba> palette_;
    std::vector<Tag> tags_;
};

}  // namespace sm
