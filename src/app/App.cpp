#include "app/App.h"

#include "app/AppUtil.h"
#include "core/Draw.h"
#include "io/PaletteIO.h"
#include "io/PngIO.h"
#include "io/ProjectIO.h"

#include <SDL3/SDL.h>
#include <imgui_internal.h>  // DockBuilder API, BeginViewportSideBar

#include <algorithm>
#include <filesystem>

namespace sm::app {

namespace fs = std::filesystem;

namespace {

const std::vector<FileFilter> kProjectFilter = {{"SpriteMaker project", "smk"}};
const std::vector<FileFilter> kImageFilter = {{"Images", "png;gif;bmp;tga"}};
const std::vector<FileFilter> kPngFilter = {{"PNG image", "png"}};
const std::vector<FileFilter> kOpenFilter = {{"Projects and images", "smk;png;gif;bmp;tga"},
                                             {"SpriteMaker project", "smk"},
                                             {"Images", "png;gif;bmp;tga"}};
const std::vector<FileFilter> kHexFilter = {{"Hex palette", "hex"}};

std::string lowerExtension(const std::string& path) {
    std::string ext = fs::path(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return ext;
}

std::string withExtension(std::string path, const char* ext) {
    if (fs::path(path).extension().empty()) path += ext;
    return path;
}

}  // namespace

// ---------------------------------------------------------------- tools

const std::vector<ToolInfo>& allTools() {
    static const std::vector<ToolInfo> tools = {
        {Tool::Pencil, "Pencil", ImGuiKey_B, "Draw pixels. Right button uses the secondary colour."},
        {Tool::Eraser, "Eraser", ImGuiKey_E, "Erase to transparent."},
        {Tool::Fill, "Fill", ImGuiKey_G, "Flood fill an area of one colour."},
        {Tool::Eyedropper, "Eyedropper", ImGuiKey_I, "Pick a colour from the canvas. Alt+click with any tool also picks."},
        {Tool::Line, "Line", ImGuiKey_L, "Straight line. Shift snaps to 45 degrees."},
        {Tool::Rect, "Rectangle", ImGuiKey_U, "Rectangle outline (Ctrl: filled). Shift makes a square."},
        {Tool::Ellipse, "Ellipse", ImGuiKey_O, "Ellipse outline (Ctrl: filled). Shift makes a circle."},
        {Tool::Hitbox, "Hitbox", ImGuiKey_H, "Drag to add a hitbox (deals damage) to this frame."},
        {Tool::Hurtbox, "Hurtbox", ImGuiKey_J, "Drag to add a hurtbox (can be hit) to this frame."},
        {Tool::Pivot, "Pivot", ImGuiKey_P, "Click to set this frame's pivot / anchor point."},
    };
    return tools;
}

const ToolInfo& toolInfo(Tool tool) {
    for (const ToolInfo& t : allTools())
        if (t.tool == tool) return t;
    return allTools().front();
}

// ---------------------------------------------------------------- lifecycle

App::App(SDL_Window* window, SDL_Renderer* renderer) : window_(window), renderer_(renderer) {
    dialogs_.init(window);
    primary_ = makeRgba(0, 0, 0);
    secondary_ = makeRgba(255, 255, 255);
    newSprite(64, 64);
}

App::~App() = default;

void App::handleEvent(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_QUIT:
            confirmDiscard([this] { quit_ = true; });
            break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            if (e.window.windowID == SDL_GetWindowID(window_)) confirmDiscard([this] { quit_ = true; });
            break;
        case SDL_EVENT_DROP_FILE:
            if (e.drop.data) openPath(e.drop.data);
            break;
        default:
            break;
    }
}

void App::frame() {
    ImGuiIO& io = ImGui::GetIO();
    if (!ImGui::IsAnyItemActive()) propEditing_ = false;
    clampSelection();
    updatePlayback(io.DeltaTime);

    drawMenuBar();
    drawStatusBar();

    const ImGuiID dockspace = ImGui::DockSpaceOverViewport(ImGui::GetID("MainDockSpace"), ImGui::GetMainViewport());
    setupDockLayout(dockspace);

    drawCanvasPanel();
    drawToolsPanel();
    drawColorPanel();
    drawPalettePanel();
    drawPreviewPanel();
    drawPropertiesPanel();
    drawTimelinePanel();

    handleShortcuts();
    drawModals();
    dialogs_.update();
    if (showImGuiDemo_) ImGui::ShowDemoWindow(&showImGuiDemo_);
    updateWindowTitle();
}

void App::setupDockLayout(unsigned dockspaceId) {
    ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
    const bool needsLayout = resetLayout_ || !node || (node->IsLeafNode() && node->Windows.Size == 0);
    if (!needsLayout) return;
    resetLayout_ = false;

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);

    ImGuiID center = dockspaceId;
    ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.17f, nullptr, &center);
    ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.25f, nullptr, &center);
    ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.26f, nullptr, &center);
    ImGuiID leftBottom = 0;
    ImGuiID leftTop = ImGui::DockBuilderSplitNode(left, ImGuiDir_Up, 0.42f, nullptr, &leftBottom);
    ImGuiID rightRest = 0;
    ImGuiID rightTop = ImGui::DockBuilderSplitNode(right, ImGuiDir_Up, 0.34f, nullptr, &rightRest);
    ImGuiID rightBottom = 0;
    ImGuiID rightMid = ImGui::DockBuilderSplitNode(rightRest, ImGuiDir_Up, 0.60f, nullptr, &rightBottom);

    ImGui::DockBuilderDockWindow("Canvas", center);
    ImGui::DockBuilderDockWindow("Tools", leftTop);
    ImGui::DockBuilderDockWindow("Color", leftBottom);
    ImGui::DockBuilderDockWindow("Preview", rightTop);
    ImGui::DockBuilderDockWindow("Properties", rightMid);
    ImGui::DockBuilderDockWindow("Palette", rightBottom);
    ImGui::DockBuilderDockWindow("Timeline", bottom);
    ImGui::DockBuilderFinish(dockspaceId);
}

void App::drawStatusBar() {
    const float height = ImGui::GetFrameHeight();
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;
    if (ImGui::BeginViewportSideBar("##StatusBar", ImGui::GetMainViewport(), ImGuiDir_Down, height, flags)) {
        if (ImGui::BeginMenuBar()) {
            const Sprite& s = doc_->sprite();
            ImGui::Text("%dx%d", s.width(), s.height());
            ImGui::Separator();
            ImGui::Text("Frame %d/%d  Layer %d/%d", frame_ + 1, s.frameCount(), layer_ + 1, s.layerCount());
            ImGui::Separator();
            if (hoverOnCanvas_) ImGui::Text("(%d, %d)", hoverPx_.x, hoverPx_.y);
            else ImGui::TextDisabled("(-, -)");
            ImGui::Separator();
            ImGui::Text("%d%%", int(zoom_ * 100));
            ImGui::Separator();
            ImGui::TextUnformatted(toolInfo(tool_).name);
            if (!status_.empty() && ImGui::GetTime() - statusTime_ < 6.0) {
                ImGui::Separator();
                if (statusIsError_) ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", status_.c_str());
                else ImGui::TextUnformatted(status_.c_str());
            }
            ImGui::EndMenuBar();
        }
    }
    ImGui::End();
}

void App::updateWindowTitle() {
    std::string title = doc_->displayName() + (doc_->dirty() ? " *" : "") + " - SpriteMaker";
    if (title != windowTitle_) {
        windowTitle_ = title;
        SDL_SetWindowTitle(window_, title.c_str());
    }
}

// ---------------------------------------------------------------- shortcuts

void App::handleShortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) return;

    auto chord = [](ImGuiKeyChord c) { return ImGui::IsKeyChordPressed(c); };

    if (chord(ImGuiMod_Ctrl | ImGuiKey_Z)) undo();
    if (chord(ImGuiMod_Ctrl | ImGuiKey_Y) || chord(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z)) redo();
    if (chord(ImGuiMod_Ctrl | ImGuiKey_N)) openNewModal_ = true;
    if (chord(ImGuiMod_Ctrl | ImGuiKey_O)) openDialog();
    if (chord(ImGuiMod_Ctrl | ImGuiKey_S)) save();
    if (chord(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S)) saveAs();
    if (chord(ImGuiMod_Ctrl | ImGuiKey_E)) openExportSheetModal_ = true;
    if (chord(ImGuiMod_Ctrl | ImGuiKey_G)) showGrid_ = !showGrid_;
    if (chord(ImGuiMod_Ctrl | ImGuiKey_0)) requestFit();
    if (chord(ImGuiMod_Ctrl | ImGuiKey_Q)) confirmDiscard([this] { quit_ = true; });
    if (chord(ImGuiMod_Alt | ImGuiKey_N)) addFrame(true);
    if (chord(ImGuiMod_Alt | ImGuiKey_B)) addFrame(false);
    if (chord(ImGuiMod_Shift | ImGuiKey_N)) addLayer();

    if (io.KeyCtrl || io.KeyAlt || io.KeySuper) return;  // plain keys below

    if (!stroking_) {
        for (const ToolInfo& t : allTools())
            if (ImGui::IsKeyPressed(t.key, false) && !io.KeyShift) tool_ = t.tool;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_X, false)) std::swap(primary_, secondary_);
    if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) brushSize_ = std::max(1, brushSize_ - 1);
    if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) brushSize_ = std::min(32, brushSize_ + 1);
    if (ImGui::IsKeyPressed(ImGuiKey_Equal) || ImGui::IsKeyPressed(ImGuiKey_KeypadAdd)) zoomStep(+1);
    if (ImGui::IsKeyPressed(ImGuiKey_Minus) || ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract)) zoomStep(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) togglePlay();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && stroking_) toolCancel();

    const int fc = doc_->sprite().frameCount();
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_Comma)) selectFrame((frame_ + fc - 1) % fc);
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_Period)) selectFrame((frame_ + 1) % fc);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) selectLayer(std::min(layer_ + 1, doc_->sprite().layerCount() - 1));
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) selectLayer(std::max(layer_ - 1, 0));
}

// ---------------------------------------------------------------- documents

void App::setDocument(std::unique_ptr<Document> doc) {
    if (stroking_) toolCancel();
    doc_ = std::move(doc);
    layer_ = 0;
    frame_ = 0;
    playing_ = false;
    playTag_ = -1;
    paletteSel_ = -1;
    frameCache_.clear();
    celInfo_.clear();
    celInfoRevision_ = 0;
    requestFit();
}

void App::newSprite(int width, int height) {
    setDocument(std::make_unique<Document>(Sprite(width, height)));
}

void App::openPath(const std::string& path) {
    confirmDiscard([this, path] {
        std::string err;
        if (lowerExtension(path) == ".smk") {
            auto sprite = io::loadProject(path, &err);
            if (!sprite) return showError(err);
            auto doc = std::make_unique<Document>(std::move(*sprite));
            doc->setPath(path);
            setDocument(std::move(doc));
            setStatus("Opened " + path);
            return;
        }
        auto image = io::loadImage(path, &err);
        if (!image) return showError(err);
        // Wide strips / grids are probably sprite sheets: offer to split them.
        if (image->width() >= 2 * image->height() || image->height() >= 2 * image->width()) {
            importSheetImage_ = std::move(*image);
            importSheetName_ = fs::path(path).filename().string();
            importFrameH_ = std::min(importSheetImage_.width(), importSheetImage_.height());
            importFrameW_ = importFrameH_;
            openImportSheetModal_ = true;
            return;
        }
        Sprite s(image->width(), image->height());
        s.cel(0, 0) = std::move(*image);
        setDocument(std::make_unique<Document>(std::move(s)));
        setStatus("Imported " + path);
    });
}

bool App::saveTo(const std::string& path) {
    std::string err;
    if (!io::saveProject(doc_->sprite(), path, &err)) {
        showError(err);
        return false;
    }
    doc_->setPath(path);
    doc_->markClean();
    setStatus("Saved " + path);
    return true;
}

void App::save(std::function<void()> after) {
    if (doc_->path().empty() || lowerExtension(doc_->path()) != ".smk") return saveAs(std::move(after));
    if (saveTo(doc_->path()) && after) after();
}

void App::saveAs(std::function<void()> after) {
    const std::string name = doc_->path().empty() ? "sprite.smk" : fs::path(doc_->path()).stem().string() + ".smk";
    dialogs_.save("Save project", kProjectFilter, [this, after](const std::string& path) {
        if (saveTo(withExtension(path, ".smk")) && after) after();
    }, defaultDialogPath(name));
}

void App::openDialog() {
    dialogs_.open("Open project or image", kOpenFilter, [this](const std::string& path) { openPath(path); },
                  defaultDialogPath(""));
}

void App::importImageAsLayerDialog() {
    dialogs_.open("Import image as new layer", kImageFilter, [this](const std::string& path) {
        std::string err;
        auto image = io::loadImage(path, &err);
        if (!image) return showError(err);
        doc_->snapshot("Import Layer");
        Sprite& s = doc_->sprite();
        const int l = s.addLayer(layer_, fs::path(path).stem().string());
        Image& cel = s.cel(l, frame_);
        for (int y = 0; y < std::min(cel.height(), image->height()); ++y)
            for (int x = 0; x < std::min(cel.width(), image->width()); ++x) cel.set(x, y, image->get(x, y));
        layer_ = l;
        doc_->markDirty();
        setStatus("Imported " + path + " into a new layer");
    }, defaultDialogPath(""));
}

void App::exportFrameDialog() {
    const std::string name = (doc_->path().empty() ? std::string("frame") : fs::path(doc_->path()).stem().string()) +
                             "_" + std::to_string(frame_ + 1) + ".png";
    dialogs_.save("Export frame as PNG", kPngFilter, [this](const std::string& path) {
        std::string err;
        const std::string out = withExtension(path, ".png");
        if (io::savePng(doc_->sprite().flatten(frame_), out, &err)) setStatus("Exported " + out);
        else showError(err);
    }, defaultDialogPath(name));
}

void App::exportSheetDialog() {
    const std::string name = (doc_->path().empty() ? std::string("sheet") : fs::path(doc_->path()).stem().string()) + ".png";
    dialogs_.save("Export sprite sheet (PNG + JSON)", kPngFilter, [this](const std::string& path) {
        std::string err;
        const std::string out = withExtension(path, ".png");
        if (io::exportSheet(doc_->sprite(), out, sheetOptions_, &err))
            setStatus("Exported " + out + " and " + fs::path(out).replace_extension(".json").filename().string());
        else
            showError(err);
    }, defaultDialogPath(name));
}

void App::importPaletteDialog() {
    dialogs_.open("Load palette", kHexFilter, [this](const std::string& path) {
        std::string err;
        auto pal = io::loadHexPalette(path, &err);
        if (!pal) return showError(err);
        doc_->snapshot("Load Palette");
        doc_->sprite().palette() = std::move(*pal);
        doc_->markDirty();
        paletteSel_ = -1;
    }, defaultDialogPath(""));
}

void App::exportPaletteDialog() {
    dialogs_.save("Save palette", kHexFilter, [this](const std::string& path) {
        std::string err;
        const std::string out = withExtension(path, ".hex");
        if (io::saveHexPalette(doc_->sprite().palette(), out, &err)) setStatus("Saved palette " + out);
        else showError(err);
    }, defaultDialogPath("palette.hex"));
}

std::string App::defaultDialogPath(const std::string& fileName) const {
    if (doc_ && !doc_->path().empty()) {
        fs::path dir = fs::path(doc_->path()).parent_path();
        return (fileName.empty() ? dir : dir / fileName).string();
    }
    return fileName;
}

void App::confirmDiscard(std::function<void()> action) {
    if (!doc_ || !doc_->dirty()) {
        action();
        return;
    }
    pendingAction_ = std::move(action);
    openUnsavedModal_ = true;
}

// ---------------------------------------------------------------- editing actions

void App::undo() {
    if (stroking_) toolCancel();
    const std::string label = doc_->history().undoLabel();
    if (doc_->undo()) setStatus("Undo " + label);
    clampSelection();
}

void App::redo() {
    if (stroking_) toolCancel();
    const std::string label = doc_->history().redoLabel();
    if (doc_->redo()) setStatus("Redo " + label);
    clampSelection();
}

void App::addLayer() {
    doc_->snapshot("New Layer");
    Sprite& s = doc_->sprite();
    layer_ = s.addLayer(layer_, s.uniqueLayerName());
    doc_->markDirty();
}

void App::removeLayer() {
    if (doc_->sprite().layerCount() <= 1) return setStatus("A sprite needs at least one layer", true);
    doc_->snapshot("Delete Layer");
    doc_->sprite().removeLayer(layer_);
    doc_->markDirty();
    clampSelection();
}

void App::moveLayer(int delta) {
    const int to = layer_ + delta;
    if (to < 0 || to >= doc_->sprite().layerCount()) return;
    doc_->snapshot("Move Layer");
    doc_->sprite().moveLayer(layer_, to);
    layer_ = to;
    doc_->markDirty();
}

void App::addFrame(bool duplicate) {
    doc_->snapshot(duplicate ? "Duplicate Frame" : "New Frame");
    frame_ = doc_->sprite().addFrame(frame_, duplicate);
    doc_->markDirty();
}

void App::removeFrame() {
    if (doc_->sprite().frameCount() <= 1) return setStatus("A sprite needs at least one frame", true);
    doc_->snapshot("Delete Frame");
    doc_->sprite().removeFrame(frame_);
    doc_->markDirty();
    clampSelection();
}

void App::moveFrame(int delta) {
    const int to = frame_ + delta;
    if (to < 0 || to >= doc_->sprite().frameCount()) return;
    doc_->snapshot("Move Frame");
    doc_->sprite().moveFrame(frame_, to);
    frame_ = to;
    doc_->markDirty();
}

void App::selectFrame(int frame) {
    if (stroking_) toolEnd();
    frame_ = std::clamp(frame, 0, doc_->sprite().frameCount() - 1);
}

void App::selectLayer(int layer) {
    if (stroking_) toolEnd();
    layer_ = std::clamp(layer, 0, doc_->sprite().layerCount() - 1);
}

void App::flipCel(bool horizontal) {
    if (!layerEditable(true)) return;
    doc_->beginCelEdit(layer_, frame_);
    Image& cel = doc_->sprite().cel(layer_, frame_);
    horizontal ? draw::flipHorizontal(cel) : draw::flipVertical(cel);
    doc_->endCelEdit(horizontal ? "Flip Horizontal" : "Flip Vertical");
}

void App::clearCel() {
    if (!layerEditable(true)) return;
    doc_->beginCelEdit(layer_, frame_);
    doc_->sprite().cel(layer_, frame_).fill(kTransparent);
    doc_->endCelEdit("Clear Cel");
}

void App::copyBoxesFromPrevious() {
    if (frame_ == 0) return setStatus("No previous frame", true);
    doc_->snapshot("Copy Boxes");
    Sprite& s = doc_->sprite();
    s.frame(frame_).hitboxes = s.frame(frame_ - 1).hitboxes;
    s.frame(frame_).hurtboxes = s.frame(frame_ - 1).hurtboxes;
    s.frame(frame_).pivot = s.frame(frame_ - 1).pivot;
    doc_->markDirty();
}

// ---------------------------------------------------------------- playback

void App::togglePlay() {
    if (stroking_) toolEnd();
    playing_ = !playing_;
    playAccumMs_ = 0;
    pingPongDir_ = 1;
}

void App::updatePlayback(float dtSeconds) {
    if (!playing_) return;
    const Sprite& s = doc_->sprite();
    int from = 0, to = s.frameCount() - 1;
    Direction dir = Direction::Forward;
    if (playTag_ >= 0 && playTag_ < int(s.tags().size())) {
        const Tag& t = s.tags()[std::size_t(playTag_)];
        from = std::clamp(t.from, 0, s.frameCount() - 1);
        to = std::clamp(t.to, from, s.frameCount() - 1);
        dir = t.direction;
    }
    if (frame_ < from || frame_ > to) {
        frame_ = dir == Direction::Reverse ? to : from;
        playAccumMs_ = 0;
    }
    playAccumMs_ += dtSeconds * 1000.0f;
    for (int guard = 0; guard < 1000; ++guard) {
        const int duration = std::max(1, s.frame(frame_).durationMs);
        if (playAccumMs_ < float(duration)) break;
        playAccumMs_ -= float(duration);
        if (from == to) continue;
        switch (dir) {
            case Direction::Forward: frame_ = frame_ >= to ? from : frame_ + 1; break;
            case Direction::Reverse: frame_ = frame_ <= from ? to : frame_ - 1; break;
            case Direction::PingPong: {
                int next = frame_ + pingPongDir_;
                if (next > to) { pingPongDir_ = -1; next = frame_ - 1; }
                if (next < from) { pingPongDir_ = 1; next = frame_ + 1; }
                frame_ = next;
                break;
            }
        }
    }
}

// ---------------------------------------------------------------- helpers

void App::setStatus(std::string message, bool isError) {
    status_ = std::move(message);
    statusIsError_ = isError;
    statusTime_ = ImGui::GetTime();
}

void App::showError(std::string message) {
    setStatus(message, true);
    errorText_ = std::move(message);
    openErrorModal_ = true;
}

bool App::layerEditable(bool report) {
    const Layer& l = doc_->sprite().layer(layer_);
    if (l.locked) {
        if (report) setStatus("Layer \"" + l.name + "\" is locked", true);
        return false;
    }
    if (!l.visible) {
        if (report) setStatus("Layer \"" + l.name + "\" is hidden", true);
        return false;
    }
    return true;
}

void App::clampSelection() {
    const Sprite& s = doc_->sprite();
    layer_ = std::clamp(layer_, 0, s.layerCount() - 1);
    frame_ = std::clamp(frame_, 0, s.frameCount() - 1);
    if (playTag_ >= int(s.tags().size())) playTag_ = -1;
    if (paletteSel_ >= int(s.palette().size())) paletteSel_ = -1;
}

Texture& App::frameTexture(int frame) {
    const Sprite& s = doc_->sprite();
    if (frameCache_.size() != std::size_t(s.frameCount())) frameCache_.resize(std::size_t(s.frameCount()));
    FrameCache& c = frameCache_[std::size_t(frame)];
    if (c.revision != doc_->revision() || !c.texture.valid()) {
        s.flattenInto(frame, c.image);
        c.texture.upload(renderer_, c.image);
        c.revision = doc_->revision();
    }
    return c.texture;
}

bool App::celHasContent(int layer, int frame) {
    const Sprite& s = doc_->sprite();
    if (celInfoRevision_ != doc_->revision() || celInfo_.size() != std::size_t(s.layerCount()) ||
        (!celInfo_.empty() && celInfo_[0].size() != std::size_t(s.frameCount()))) {
        celInfo_.assign(std::size_t(s.layerCount()), std::vector<char>(std::size_t(s.frameCount()), 0));
        for (int l = 0; l < s.layerCount(); ++l)
            for (int f = 0; f < s.frameCount(); ++f)
                celInfo_[std::size_t(l)][std::size_t(f)] = !s.cel(l, f).isFullyTransparent();
        celInfoRevision_ = doc_->revision();
    }
    return celInfo_[std::size_t(layer)][std::size_t(frame)] != 0;
}

bool App::propEdit(bool changed, const char* label) {
    if (!changed) return false;
    if (!propEditing_) {
        doc_->snapshot(label);
        propEditing_ = true;
    }
    return true;
}

// ---------------------------------------------------------------- demo content

void App::loadDemoSprite() {
    confirmDiscard([this] {
        // A simple original brawler figure: idle bob (2 frames) + punch with an energy burst (3 frames).
        Sprite s(64, 64);
        s.layer(0).name = "Body";
        const int fx = s.addLayer(0, "FX");
        for (int i = 1; i < 5; ++i) s.addFrame(i - 1, false);

        const Rgba outline = makeRgba(27, 27, 36), skin = makeRgba(234, 176, 138), gi = makeRgba(255, 138, 30),
                   belt = makeRgba(31, 95, 194), hair = makeRgba(58, 58, 74), energy = makeRgba(138, 216, 255),
                   core = makeRgba(214, 246, 255);
        const int armReach[5] = {0, 0, 4, 12, 8};
        for (int f = 0; f < 5; ++f) {
            Image& img = s.cel(0, f);
            const int bob = (f == 1) ? 1 : 0;
            const int cx = 26;
            draw::ellipse(img, {cx - 6, 40 + bob}, {cx - 2, 56}, gi, true);   // back leg
            draw::ellipse(img, {cx + 2, 40 + bob}, {cx + 6, 56}, gi, true);   // front leg
            draw::rect(img, {cx - 6, 57}, {cx - 1, 59}, outline, 1, true);    // feet
            draw::rect(img, {cx + 2, 57}, {cx + 7, 59}, outline, 1, true);
            draw::rect(img, {cx - 7, 26 + bob}, {cx + 7, 41 + bob}, gi, 1, true);  // torso
            draw::rect(img, {cx - 7, 38 + bob}, {cx + 7, 40 + bob}, belt, 1, true);
            draw::ellipse(img, {cx - 6, 12 + bob}, {cx + 6, 25 + bob}, skin, true);  // head
            draw::ellipse(img, {cx - 7, 8 + bob}, {cx + 7, 17 + bob}, hair, true);
            draw::dab(img, cx + 3, 19 + bob, outline, 1);  // eye
            const int reach = armReach[f];
            draw::line(img, {cx + 6, 30 + bob}, {cx + 12 + reach, 30 + bob}, skin, 3);  // arm
            draw::rect(img, {cx + 12 + reach, 28 + bob}, {cx + 15 + reach, 32 + bob}, skin, 1, true);  // fist

            Frame& fr = s.frame(f);
            fr.durationMs = f < 2 ? 220 : 80;
            fr.pivot = {cx, 59};
            fr.hurtboxes.push_back({cx - 8, 8 + bob, 17, 52});
            if (f >= 3) fr.hitboxes.push_back({cx + 11 + reach, 26, 7, 9});
        }
        draw::ellipse(s.cel(fx, 3), {48, 22}, {62, 38}, energy, true);
        draw::ellipse(s.cel(fx, 3), {52, 26}, {59, 34}, core, true);
        draw::ellipse(s.cel(fx, 4), {50, 24}, {60, 36}, withAlpha(energy, 140), true);
        s.frame(3).hitboxes.push_back({48, 22, 15, 17});

        s.tags().push_back({"idle", 0, 1, Direction::PingPong});
        s.tags().push_back({"punch", 2, 4, Direction::Forward});
        setDocument(std::make_unique<Document>(std::move(s)));
        frame_ = 3;
        setStatus("Loaded demo sprite");
    });
}

}  // namespace sm::app
