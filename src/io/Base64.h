#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace sm::io {

std::string base64Encode(const unsigned char* data, std::size_t size);
// Returns false on invalid characters or length.
bool base64Decode(std::string_view text, std::vector<unsigned char>& out);

}  // namespace sm::io
