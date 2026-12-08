#include "app/Texture.h"

#include <SDL3/SDL.h>

#include <utility>

namespace sm::app {

Texture::~Texture() { reset(); }

Texture::Texture(Texture&& other) noexcept
    : tex_(std::exchange(other.tex_, nullptr)), w_(std::exchange(other.w_, 0)), h_(std::exchange(other.h_, 0)) {}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        reset();
        tex_ = std::exchange(other.tex_, nullptr);
        w_ = std::exchange(other.w_, 0);
        h_ = std::exchange(other.h_, 0);
    }
    return *this;
}

void Texture::reset() {
    if (tex_) SDL_DestroyTexture(tex_);
    tex_ = nullptr;
    w_ = h_ = 0;
}

bool Texture::upload(SDL_Renderer* renderer, const Image& image) {
    if (image.empty()) {
        reset();
        return false;
    }
    if (!tex_ || w_ != image.width() || h_ != image.height()) {
        reset();
        tex_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                 image.width(), image.height());
        if (!tex_) {
            SDL_Log("SDL_CreateTexture failed: %s", SDL_GetError());
            return false;
        }
        SDL_SetTextureBlendMode(tex_, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(tex_, SDL_SCALEMODE_NEAREST);
        w_ = image.width();
        h_ = image.height();
    }
    return SDL_UpdateTexture(tex_, nullptr, image.data(), image.width() * 4);
}

}  // namespace sm::app
