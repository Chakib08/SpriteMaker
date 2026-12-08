#include "core/Draw.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace sm::draw {

void dab(Image& img, int x, int y, Rgba color, int size) {
    if (size <= 1) {
        img.setClipped(x, y, color);
        return;
    }
    const int x0 = x - (size - 1) / 2;
    const int y0 = y - (size - 1) / 2;
    for (int dy = 0; dy < size; ++dy)
        for (int dx = 0; dx < size; ++dx)
            img.setClipped(x0 + dx, y0 + dy, color);
}

void line(Image& img, Point a, Point b, Rgba color, int size) {
    int x0 = a.x, y0 = a.y;
    const int dx = std::abs(b.x - a.x), sx = a.x < b.x ? 1 : -1;
    const int dy = -std::abs(b.y - a.y), sy = a.y < b.y ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        dab(img, x0, y0, color, size);
        if (x0 == b.x && y0 == b.y) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

Box boxFromCorners(Point a, Point b) {
    const int x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x);
    const int y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y);
    return Box{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
}

void rect(Image& img, Point a, Point b, Rgba color, int size, bool filled) {
    const Box r = boxFromCorners(a, b);
    if (filled) {
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x)
                img.setClipped(x, y, color);
        return;
    }
    const int x1 = r.x + r.w - 1, y1 = r.y + r.h - 1;
    line(img, {r.x, r.y}, {x1, r.y}, color, size);
    line(img, {x1, r.y}, {x1, y1}, color, size);
    line(img, {x1, y1}, {r.x, y1}, color, size);
    line(img, {r.x, y1}, {r.x, r.y}, color, size);
}

void ellipse(Image& img, Point pa, Point pb, Rgba color, bool filled) {
    // Alois Zingl's integer ellipse-in-rectangle algorithm; handles even and odd sizes.
    long long x0 = pa.x, y0 = pa.y, x1 = pb.x, y1 = pb.y;
    long long a = std::llabs(x1 - x0), b = std::llabs(y1 - y0), b1 = b & 1;
    long long dx = 4 * (1 - a) * b * b, dy = 4 * (b1 + 1) * a * a;
    long long err = dx + dy + b1 * a * a, e2;

    if (x0 > x1) { x0 = x1; x1 += a; }
    if (y0 > y1) y0 = y1;
    y0 += (b + 1) / 2;
    y1 = y0 - b1;
    a *= 8 * a;
    b1 = 8 * b * b;

    auto span = [&](long long xa, long long xb, long long y) {
        if (filled) {
            for (long long x = xa; x <= xb; ++x) img.setClipped(int(x), int(y), color);
        } else {
            img.setClipped(int(xa), int(y), color);
            img.setClipped(int(xb), int(y), color);
        }
    };

    do {
        span(x0, x1, y0);
        span(x0, x1, y1);
        e2 = 2 * err;
        if (e2 <= dy) { y0++; y1--; err += dy += a; }
        if (e2 >= dx || 2 * err > dy) { x0++; x1--; err += dx += b1; }
    } while (x0 <= x1);

    while (y0 - y1 < b) {  // finish the tips of very flat ellipses
        span(x0 - 1, x1 + 1, y0++);
        span(x0 - 1, x1 + 1, y1--);
    }
}

int floodFill(Image& img, int x, int y, Rgba color, bool contiguous) {
    if (!img.contains(x, y)) return 0;
    const Rgba target = img.get(x, y);
    if (target == color) return 0;

    int changed = 0;
    if (!contiguous) {
        Rgba* p = img.data();
        for (std::size_t i = 0; i < img.pixelCount(); ++i)
            if (p[i] == target) { p[i] = color; ++changed; }
        return changed;
    }

    // Scanline fill: fill a horizontal run, then queue runs above and below.
    std::vector<Point> stack{{x, y}};
    while (!stack.empty()) {
        Point p = stack.back();
        stack.pop_back();
        if (img.getOr(p.x, p.y, ~target) != target) continue;
        int left = p.x;
        while (left > 0 && img.get(left - 1, p.y) == target) --left;
        int right = p.x;
        while (right + 1 < img.width() && img.get(right + 1, p.y) == target) ++right;
        for (int i = left; i <= right; ++i) {
            img.set(i, p.y, color);
            ++changed;
        }
        for (int ny : {p.y - 1, p.y + 1}) {
            if (ny < 0 || ny >= img.height()) continue;
            bool inRun = false;
            for (int i = left; i <= right; ++i) {
                const bool match = img.get(i, ny) == target;
                if (match && !inRun) stack.push_back({i, ny});
                inRun = match;
            }
        }
    }
    return changed;
}

void flipHorizontal(Image& img) {
    for (int y = 0; y < img.height(); ++y)
        std::reverse(img.data() + std::size_t(y) * std::size_t(img.width()),
                     img.data() + std::size_t(y + 1) * std::size_t(img.width()));
}

void flipVertical(Image& img) {
    const std::size_t w = std::size_t(img.width());
    for (int y = 0; y < img.height() / 2; ++y)
        std::swap_ranges(img.data() + std::size_t(y) * w, img.data() + std::size_t(y + 1) * w,
                         img.data() + std::size_t(img.height() - 1 - y) * w);
}

}  // namespace sm::draw
