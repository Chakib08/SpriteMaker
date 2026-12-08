#pragma once

#include <cstddef>
#include <vector>

namespace sm::io {

std::vector<unsigned char> zlibCompress(const unsigned char* data, std::size_t size);
// Decompresses into exactly `expectedSize` bytes. Returns false if the stream is
// corrupt or does not decode to that size.
bool zlibDecompress(const unsigned char* data, std::size_t size, std::size_t expectedSize,
                    std::vector<unsigned char>& out);

}  // namespace sm::io
