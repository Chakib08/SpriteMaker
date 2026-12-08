#pragma once

#include "core/Image.h"

#include <imgui.h>

struct SDL_Renderer;
struct SDL_Texture;

namespace sm::app {

// GPU copy of an Image, drawn by Dear ImGui. Nearest-neighbour filtered and
// alpha-blended. Re-created automatically when the image size changes.
class Texture {
public:
    Texture() = default;
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    bool upload(SDL_Renderer* renderer, const Image& image);
    void reset();

    ImTextureID id() const { return ImTextureID(reinterpret_cast<std::uintptr_t>(tex_)); }
    bool valid() const { return tex_ != nullptr; }
    int width() const { return w_; }
    int height() const { return h_; }

private:
    SDL_Texture* tex_ = nullptr;
    int w_ = 0;
    int h_ = 0;
};

}  // namespace sm::app
