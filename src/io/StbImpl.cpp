// Single translation unit holding the stb implementations, plus thin wrappers
// around stb's zlib codec (its compressor is only visible inside this TU).

#ifdef _WIN32
#define STBI_WINDOWS_UTF8
#define STBIW_WINDOWS_UTF8
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include "io/Zlib.h"

#include <cstdlib>

namespace sm::io {

std::vector<unsigned char> zlibCompress(const unsigned char* data, std::size_t size) {
    int outLen = 0;
    unsigned char* out = stbi_zlib_compress(const_cast<unsigned char*>(data), int(size), &outLen, 8);
    if (!out) return {};
    std::vector<unsigned char> result(out, out + outLen);
    STBIW_FREE(out);
    return result;
}

bool zlibDecompress(const unsigned char* data, std::size_t size, std::size_t expectedSize,
                    std::vector<unsigned char>& out) {
    out.assign(expectedSize, 0);
    const int n = stbi_zlib_decode_buffer(reinterpret_cast<char*>(out.data()), int(expectedSize),
                                          reinterpret_cast<const char*>(data), int(size));
    return n == int(expectedSize);
}

}  // namespace sm::io
