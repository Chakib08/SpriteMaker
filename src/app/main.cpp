// SpriteMaker entry point: SDL3 window + SDL_Renderer, Dear ImGui (docking).
//
// Usage: spritemaker [file.smk | image.png] [--demo] [--screenshot out.png [--frames N] [--size WxH]]
//   --demo        start with the built-in demo sprite
//   --screenshot  render N frames (default 10), save the window to a PNG and exit.
//                 Works headless with SDL_VIDEO_DRIVER=offscreen.

#include "app/App.h"
#include "io/PngIO.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

struct Options {
    std::string file;
    std::string screenshot;
    int frames = 10;
    int width = 1440;
    int height = 900;
    bool demo = false;
};

bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : nullptr; };
        if (a == "--screenshot") {
            const char* v = next();
            if (!v) return false;
            o.screenshot = v;
        } else if (a == "--frames") {
            const char* v = next();
            if (!v) return false;
            o.frames = std::max(1, std::atoi(v));
        } else if (a == "--size") {
            const char* v = next();
            if (!v || std::sscanf(v, "%dx%d", &o.width, &o.height) != 2) return false;
        } else if (a == "--demo") {
            o.demo = true;
        } else if (a == "--help" || a == "-h") {
            return false;
        } else if (!a.empty() && a[0] != '-') {
            o.file = a;
        } else {
            return false;
        }
    }
    return true;
}

void applyStyle(float scale) {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;
    style.TabRounding = 3.0f;
    style.WindowBorderSize = 1.0f;
    style.FramePadding = ImVec2(6, 4);
    style.ItemSpacing = ImVec2(6, 5);
    ImVec4* c = style.Colors;
    const ImVec4 accent(0.95f, 0.55f, 0.15f, 1.0f);  // warm orange accent
    c[ImGuiCol_WindowBg] = ImVec4(0.13f, 0.13f, 0.15f, 1.0f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.20f, 0.20f, 0.24f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.30f, 0.30f, 0.36f, 1.0f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.40f, 0.36f, 0.32f, 1.0f);
    c[ImGuiCol_HeaderActive] = ImVec4(accent.x, accent.y, accent.z, 0.8f);
    c[ImGuiCol_Button] = ImVec4(0.25f, 0.25f, 0.30f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.38f, 0.34f, 0.30f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(accent.x * 0.8f, accent.y * 0.8f, accent.z * 0.8f, 1.0f);
    c[ImGuiCol_CheckMark] = accent;
    c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = accent;
    c[ImGuiCol_TabSelected] = ImVec4(0.32f, 0.28f, 0.24f, 1.0f);
    c[ImGuiCol_TabSelectedOverline] = accent;
    c[ImGuiCol_DockingPreview] = ImVec4(accent.x, accent.y, accent.z, 0.6f);
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
}

bool saveScreenshot(SDL_Renderer* renderer, const std::string& path) {
    SDL_Surface* raw = SDL_RenderReadPixels(renderer, nullptr);
    if (!raw) {
        std::fprintf(stderr, "SDL_RenderReadPixels failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(raw);
    if (!rgba) return false;
    sm::Image img(rgba->w, rgba->h);
    for (int y = 0; y < rgba->h; ++y)
        std::memcpy(img.data() + std::size_t(y) * std::size_t(rgba->w),
                    static_cast<const unsigned char*>(rgba->pixels) + std::size_t(y) * std::size_t(rgba->pitch),
                    std::size_t(rgba->w) * 4);
    SDL_DestroySurface(rgba);
    std::string err;
    if (!sm::io::savePng(img, path, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return false;
    }
    std::printf("Saved screenshot to %s\n", path.c_str());
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, opt)) {
        std::fprintf(stderr,
                     "usage: spritemaker [file.smk|image.png] [--demo] "
                     "[--screenshot out.png [--frames N] [--size WxH]]\n");
        return 2;
    }

    SDL_SetAppMetadata("SpriteMaker", "0.1.0", "org.spritemaker.editor");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    const bool headless = !opt.screenshot.empty();
    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (scale <= 0.0f) scale = 1.0f;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
    SDL_Window* window = SDL_CreateWindow("SpriteMaker", int(float(opt.width) * scale), int(float(opt.height) * scale), flags);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, headless ? 0 : 1);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(window);
    SDL_Log("Renderer: %s", SDL_GetRendererName(renderer));

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    // No ImGui keyboard navigation: Space (pan) and the arrow keys (frames/layers) belong to the editor.
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsMoveFromTitleBarOnly = true;

    // Keep the panel layout in the per-user config dir rather than the working directory.
    std::string iniPath;
    if (headless) {
        io.IniFilename = nullptr;  // screenshots always use the default layout
    } else if (char* pref = SDL_GetPrefPath("SpriteMaker", "SpriteMaker")) {
        iniPath = std::string(pref) + "layout.ini";
        SDL_free(pref);
        io.IniFilename = iniPath.c_str();
    }

    applyStyle(scale);
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    int exitCode = 0;
    {
        sm::app::App app(window, renderer);
        if (opt.demo) app.loadDemoSprite();
        if (!opt.file.empty()) app.openPath(opt.file);

        int framesRendered = 0;
        int busyFrames = 3;  // keep rendering a few frames after input so ImGui can settle
        while (!app.wantsQuit()) {
            // Sleep while idle instead of redrawing at full speed.
            if (!headless && !app.isAnimating() && busyFrames <= 0) SDL_WaitEventTimeout(nullptr, 250);
            SDL_Event event;
            bool hadEvent = false;
            while (SDL_PollEvent(&event)) {
                hadEvent = true;
                ImGui_ImplSDL3_ProcessEvent(&event);
                app.handleEvent(event);
            }
            busyFrames = hadEvent ? 3 : busyFrames - 1;

            if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
                SDL_Delay(10);
                continue;
            }

            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();
            app.frame();
            ImGui::Render();

            SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 24, 24, 28, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);

            if (headless && ++framesRendered >= opt.frames) {
                if (!saveScreenshot(renderer, opt.screenshot)) exitCode = 1;
                break;
            }
            SDL_RenderPresent(renderer);
        }
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return exitCode;
}
