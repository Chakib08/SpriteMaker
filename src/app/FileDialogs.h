#pragma once

#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

struct SDL_Window;

namespace sm::app {

struct FileFilter {
    std::string name;     // "PNG image"
    std::string pattern;  // "png;gif" (no dots, semicolon separated)
};

// Native open/save dialogs (SDL3: Windows/macOS dialogs, xdg-desktop-portal
// or zenity on Linux). SDL may report results from another thread, so they
// are queued and delivered on the UI thread in update(). When no native
// dialog is available, or SPRITEMAKER_NO_NATIVE_DIALOGS is set, an in-app
// path prompt is shown instead.
class FileDialogs {
public:
    using Callback = std::function<void(const std::string& path)>;

    void init(SDL_Window* window);
    void open(const std::string& title, std::vector<FileFilter> filters, Callback onChosen,
              const std::string& defaultPath = {});
    void save(const std::string& title, std::vector<FileFilter> filters, Callback onChosen,
              const std::string& defaultPath = {});

    // Call once per frame inside the ImGui frame: delivers results, draws the fallback prompt.
    void update();

private:
    struct Request {
        bool save = false;
        std::string title;
        std::vector<FileFilter> filters;
        std::string defaultPath;
        Callback callback;
    };
    struct Result {
        int id = 0;
        enum Status { Chosen, Cancelled, Failed } status = Cancelled;
        std::string path;
    };

    struct InFlight;

    void show(Request request);
    void startFallback(Request request);
    static void sdlCallback(void* userdata, const char* const* files, int filter);

    SDL_Window* window_ = nullptr;
    bool forceFallback_ = false;
    int nextId_ = 1;
    std::map<int, Request> pending_;

    std::mutex mutex_;
    std::vector<Result> results_;

    bool fallbackActive_ = false;
    bool fallbackOpenRequested_ = false;
    Request fallback_;
    std::string fallbackPath_;
};

}  // namespace sm::app
