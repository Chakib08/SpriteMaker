#include "app/FileDialogs.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_stdlib.h>

#include <cstdlib>
#include <memory>

namespace sm::app {

namespace {
constexpr const char* kFallbackPopup = "Choose file##fallback";
}  // namespace

// Owned by SDL while a native dialog is open; freed in the callback.
struct FileDialogs::InFlight {
    FileDialogs* self;
    int id;
    std::vector<SDL_DialogFileFilter> filters;  // points into the stored Request's strings
};

void FileDialogs::init(SDL_Window* window) {
    window_ = window;
    const char* env = std::getenv("SPRITEMAKER_NO_NATIVE_DIALOGS");
    forceFallback_ = env && *env && std::string(env) != "0";
}

void FileDialogs::open(const std::string& title, std::vector<FileFilter> filters, Callback onChosen,
                       const std::string& defaultPath) {
    show(Request{false, title, std::move(filters), defaultPath, std::move(onChosen)});
}

void FileDialogs::save(const std::string& title, std::vector<FileFilter> filters, Callback onChosen,
                       const std::string& defaultPath) {
    show(Request{true, title, std::move(filters), defaultPath, std::move(onChosen)});
}

void FileDialogs::show(Request request) {
    if (forceFallback_ || !window_) {
        startFallback(std::move(request));
        return;
    }
    const int id = nextId_++;
    Request& stored = pending_[id] = std::move(request);

    // SDL keeps pointers to the filter strings until the callback fires; they
    // live in `stored` (a std::map node, so its address is stable).
    auto* flight = new InFlight{this, id, {}};
    for (const FileFilter& f : stored.filters) flight->filters.push_back({f.name.c_str(), f.pattern.c_str()});

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window_);
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, flight->filters.data());
    SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, Sint64(flight->filters.size()));
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, stored.title.c_str());
    if (!stored.defaultPath.empty())
        SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_LOCATION_STRING, stored.defaultPath.c_str());
    SDL_SetBooleanProperty(props, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, false);
    SDL_ShowFileDialogWithProperties(stored.save ? SDL_FILEDIALOG_SAVEFILE : SDL_FILEDIALOG_OPENFILE,
                                     &FileDialogs::sdlCallback, flight, props);
    SDL_DestroyProperties(props);
}

void FileDialogs::sdlCallback(void* userdata, const char* const* files, int /*filter*/) {
    std::unique_ptr<InFlight> flight(static_cast<InFlight*>(userdata));
    Result r{flight->id, Result::Cancelled, {}};
    if (!files) {
        SDL_Log("File dialog unavailable: %s", SDL_GetError());
        r.status = Result::Failed;
    } else if (files[0]) {
        r.status = Result::Chosen;
        r.path = files[0];
    }
    std::lock_guard lock(flight->self->mutex_);
    flight->self->results_.push_back(std::move(r));
}

void FileDialogs::startFallback(Request request) {
    fallbackPath_ = request.defaultPath;
    fallback_ = std::move(request);
    fallbackActive_ = true;
    fallbackOpenRequested_ = true;
}

void FileDialogs::update() {
    std::vector<Result> ready;
    {
        std::lock_guard lock(mutex_);
        ready.swap(results_);
    }
    for (Result& r : ready) {
        auto it = pending_.find(r.id);
        if (it == pending_.end()) continue;
        Request req = std::move(it->second);
        pending_.erase(it);
        if (r.status == Result::Chosen) {
            req.callback(r.path);
        } else if (r.status == Result::Failed) {
            startFallback(std::move(req));  // no portal/zenity: ask for a path in-app
        }
    }

    if (!fallbackActive_) return;
    if (fallbackOpenRequested_) {
        ImGui::OpenPopup(kFallbackPopup);
        fallbackOpenRequested_ = false;
    }
    ImGui::SetNextWindowSize(ImVec2(520, 0), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal(kFallbackPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(fallback_.title.c_str());
        ImGui::TextDisabled("No native file dialog available; type a path.");
        std::string types;
        for (const FileFilter& f : fallback_.filters) types += (types.empty() ? "" : ", ") + f.name + " (" + f.pattern + ")";
        if (!types.empty()) ImGui::TextDisabled("Types: %s", types.c_str());
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(500);
        const bool enter = ImGui::InputText("##path", &fallbackPath_, ImGuiInputTextFlags_EnterReturnsTrue);
        const bool ok = ImGui::Button("OK", ImVec2(120, 0)) || enter;
        ImGui::SameLine();
        const bool cancel = ImGui::Button("Cancel", ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape);
        if ((ok && !fallbackPath_.empty()) || cancel) {
            ImGui::CloseCurrentPopup();
            fallbackActive_ = false;
            Request req = std::move(fallback_);
            if (ok && !cancel) req.callback(fallbackPath_);
        }
        ImGui::EndPopup();
    }
}

}  // namespace sm::app
