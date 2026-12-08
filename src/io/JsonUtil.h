#pragma once

#include "core/Sprite.h"

#include <nlohmann/json.hpp>

namespace sm::io {

nlohmann::json boxToJson(const Box& b);
Box boxFromJson(const nlohmann::json& j);
nlohmann::json tagToJson(const Tag& t);

}  // namespace sm::io
