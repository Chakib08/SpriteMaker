#pragma once

#include "core/Color.h"

#include <imgui.h>

namespace sm::app {

inline ImVec4 toVec4(Rgba c) {
    return ImVec4(red(c) / 255.0f, green(c) / 255.0f, blue(c) / 255.0f, alpha(c) / 255.0f);
}

inline Rgba fromVec4(const ImVec4& v) {
    auto ch = [](float f) { return std::uint8_t(f <= 0 ? 0 : f >= 1 ? 255 : int(f * 255.0f + 0.5f)); };
    return makeRgba(ch(v.x), ch(v.y), ch(v.z), ch(v.w));
}

// Rgba and ImU32 share the same byte layout (R in the low byte).
inline ImU32 toU32(Rgba c) { return IM_COL32(red(c), green(c), blue(c), alpha(c)); }

// UI colours for game-data overlays.
inline constexpr ImU32 kHitboxColor = IM_COL32(255, 64, 64, 255);
inline constexpr ImU32 kHitboxFill = IM_COL32(255, 64, 64, 60);
inline constexpr ImU32 kHurtboxColor = IM_COL32(64, 160, 255, 255);
inline constexpr ImU32 kHurtboxFill = IM_COL32(64, 160, 255, 50);
inline constexpr ImU32 kPivotColor = IM_COL32(255, 220, 40, 255);

}  // namespace sm::app
