#pragma once

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>

namespace sm {

static_assert(std::endian::native == std::endian::little,
              "Rgba packing assumes a little-endian host (bytes R,G,B,A in memory)");

// One pixel, straight (non-premultiplied) alpha. Packed so that its bytes in
// memory are R,G,B,A - the layout of SDL_PIXELFORMAT_RGBA32 and of PNG/stb.
using Rgba = std::uint32_t;

constexpr Rgba kTransparent = 0;

constexpr Rgba makeRgba(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    return Rgba(r) | (Rgba(g) << 8) | (Rgba(b) << 16) | (Rgba(a) << 24);
}
constexpr std::uint8_t red(Rgba c)   { return std::uint8_t(c); }
constexpr std::uint8_t green(Rgba c) { return std::uint8_t(c >> 8); }
constexpr std::uint8_t blue(Rgba c)  { return std::uint8_t(c >> 16); }
constexpr std::uint8_t alpha(Rgba c) { return std::uint8_t(c >> 24); }

constexpr Rgba withAlpha(Rgba c, std::uint8_t a) { return (c & 0x00FFFFFFu) | (Rgba(a) << 24); }

// Porter-Duff "src over dst" for straight alpha.
constexpr Rgba blendOver(Rgba dst, Rgba src) {
    const unsigned sa = alpha(src);
    if (sa == 255) return src;
    if (sa == 0) return dst;
    const unsigned da = alpha(dst);
    if (da == 0) return src;
    const unsigned outA = sa * 255 + da * (255 - sa);  // scaled by 255
    auto channel = [&](unsigned s, unsigned d) {
        return std::uint8_t((s * sa * 255 + d * da * (255 - sa) + outA / 2) / outA);
    };
    return makeRgba(channel(red(src), red(dst)), channel(green(src), green(dst)),
                    channel(blue(src), blue(dst)), std::uint8_t((outA + 127) / 255));
}

// "#rrggbbaa" (alpha always written).
std::string toHex(Rgba c);
// Accepts "rrggbb", "#rrggbb", "rrggbbaa", "#rrggbbaa". Returns false on bad input.
bool fromHex(std::string_view text, Rgba& out);

}  // namespace sm
