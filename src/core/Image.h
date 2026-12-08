#pragma once

#include "core/Color.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <vector>

namespace sm {

// A simple owned RGBA pixel buffer. Row-major, no padding.
class Image {
public:
    Image() = default;
    Image(int width, int height, Rgba fill = kTransparent)
        : w_(width), h_(height), px_(std::size_t(width) * std::size_t(height), fill) {
        assert(width >= 0 && height >= 0);
    }

    int width() const { return w_; }
    int height() const { return h_; }
    bool empty() const { return w_ == 0 || h_ == 0; }
    std::size_t pixelCount() const { return px_.size(); }

    bool contains(int x, int y) const { return x >= 0 && y >= 0 && x < w_ && y < h_; }

    Rgba get(int x, int y) const { assert(contains(x, y)); return px_[index(x, y)]; }
    void set(int x, int y, Rgba c) { assert(contains(x, y)); px_[index(x, y)] = c; }
    // Bounds-checked variants used by drawing code.
    Rgba getOr(int x, int y, Rgba fallback) const { return contains(x, y) ? px_[index(x, y)] : fallback; }
    void setClipped(int x, int y, Rgba c) { if (contains(x, y)) px_[index(x, y)] = c; }

    Rgba* data() { return px_.data(); }
    const Rgba* data() const { return px_.data(); }

    void fill(Rgba c) { std::fill(px_.begin(), px_.end(), c); }

    bool isFullyTransparent() const {
        return std::all_of(px_.begin(), px_.end(), [](Rgba c) { return alpha(c) == 0; });
    }

    bool operator==(const Image&) const = default;

private:
    std::size_t index(int x, int y) const { return std::size_t(y) * std::size_t(w_) + std::size_t(x); }

    int w_ = 0;
    int h_ = 0;
    std::vector<Rgba> px_;
};

}  // namespace sm
