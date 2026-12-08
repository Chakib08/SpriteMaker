#pragma once

#include "core/Sprite.h"

#include <optional>
#include <string>

namespace sm::io {

// Native project format (.smk): UTF-8 JSON. Non-empty cels are stored as
// zlib-compressed RGBA, base64-encoded. Everything else (layers, frame
// durations, pivots, hit/hurt boxes, tags, palette) is plain readable JSON, so
// projects diff reasonably well in git.
inline constexpr int kProjectVersion = 1;
inline constexpr const char* kProjectExtension = "smk";

std::string serializeProject(const Sprite& sprite);
std::optional<Sprite> parseProject(const std::string& json, std::string* error = nullptr);

bool saveProject(const Sprite& sprite, const std::string& path, std::string* error = nullptr);
std::optional<Sprite> loadProject(const std::string& path, std::string* error = nullptr);

// Small shared helpers for reading/writing whole files.
bool writeTextFile(const std::string& path, const std::string& text, std::string* error);
std::optional<std::string> readTextFile(const std::string& path, std::string* error);

}  // namespace sm::io
