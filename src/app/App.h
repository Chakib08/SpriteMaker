#pragma once

#include "app/FileDialogs.h"
#include "app/Texture.h"
#include "core/Document.h"
#include "io/SheetIO.h"

#include <imgui.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct SDL_Window;
struct SDL_Renderer;
union SDL_Event;

namespace sm::app {

enum class Tool { Pencil, Eraser, Fill, Eyedropper, Line, Rect, Ellipse, Hitbox, Hurtbox, Pivot };

struct ToolInfo {
    Tool tool;
    const char* name;
    ImGuiKey key;
    const char* help;
};
const std::vector<ToolInfo>& allTools();
const ToolInfo& toolInfo(Tool tool);

class App {
public:
    App(SDL_Window* window, SDL_Renderer* renderer);
    ~App();

    void handleEvent(const SDL_Event& event);
    void frame();  // builds the whole UI for one frame (between ImGui::NewFrame and Render)

    bool wantsQuit() const { return quit_; }
    bool isAnimating() const { return playing_; }

    void openPath(const std::string& path);  // .smk project or an image (asks to discard changes)
    void loadDemoSprite();

private:
    // ---- layout & chrome (App.cpp / AppMenus.cpp)
    void setupDockLayout(unsigned dockspaceId);
    void drawMenuBar();
    void drawStatusBar();
    void drawModals();
    void handleShortcuts();
    void updateWindowTitle();

    // ---- panels (Canvas.cpp / Panels.cpp / Timeline.cpp)
    void drawCanvasPanel();
    void drawToolsPanel();
    void drawColorPanel();
    void drawPalettePanel();
    void drawPropertiesPanel();
    void drawPreviewPanel();
    void drawTimelinePanel();

    // ---- canvas tools (Canvas.cpp)
    void toolBegin(Point p, int button);
    void toolMove(Point p);
    void toolEnd();
    void toolCancel();
    void pickColor(Point p, int button);
    Point constrain(Point from, Point to) const;
    void zoomAt(ImVec2 screenPos, float newZoom, ImVec2 canvasCenter);
    void requestFit() { fitFrames_ = 3; }  // re-fit for a few frames while the dock layout settles
    void zoomStep(int direction);

    // ---- document actions (App.cpp)
    void setDocument(std::unique_ptr<Document> doc);
    void newSprite(int width, int height);
    bool saveTo(const std::string& path);
    void save(std::function<void()> after = {});
    void saveAs(std::function<void()> after = {});
    void openDialog();
    void importImageAsLayerDialog();
    void exportFrameDialog();
    void exportSheetDialog();
    void importPaletteDialog();
    void exportPaletteDialog();
    void confirmDiscard(std::function<void()> action);
    void undo();
    void redo();
    void addLayer();
    void removeLayer();
    void moveLayer(int delta);
    void addFrame(bool duplicate);
    void removeFrame();
    void moveFrame(int delta);
    void selectFrame(int frame);
    void selectLayer(int layer);
    void flipCel(bool horizontal);
    void clearCel();
    void copyBoxesFromPrevious();
    void togglePlay();
    void updatePlayback(float dtSeconds);

    // ---- helpers
    void setStatus(std::string message, bool isError = false);
    void showError(std::string message);
    bool layerEditable(bool report);
    void clampSelection();
    Texture& frameTexture(int frame);
    bool celHasContent(int layer, int frame);
    std::string defaultDialogPath(const std::string& fileName) const;
    // Coalesces a run of edits on one widget into a single undo step. Call with
    // the widget's return value *before* writing the new value into the sprite.
    bool propEdit(bool changed, const char* label);

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    FileDialogs dialogs_;
    std::unique_ptr<Document> doc_;

    int layer_ = 0;
    int frame_ = 0;
    Tool tool_ = Tool::Pencil;
    int brushSize_ = 1;
    bool fillContiguous_ = true;
    Rgba primary_ = 0;
    Rgba secondary_ = 0;
    int paletteSel_ = -1;

    // Canvas view
    float zoom_ = 8.0f;
    ImVec2 pan_{0, 0};
    int fitFrames_ = 3;
    bool showGrid_ = true;
    bool showBoxes_ = true;
    bool onionSkin_ = false;
    int onionBefore_ = 1;
    int onionAfter_ = 1;
    Point hoverPx_;
    bool hoverOnCanvas_ = false;

    // Active stroke
    bool stroking_ = false;
    int strokeButton_ = 0;
    Rgba strokeColor_ = 0;
    Point strokeStart_;
    Point strokeLast_;
    Box boxPreview_;
    Point pivotPreview_;

    // Playback
    bool playing_ = false;
    int playTag_ = -1;  // -1 = all frames
    float playAccumMs_ = 0;
    int pingPongDir_ = 1;

    // Cached flattened frames + GPU textures, rebuilt when the document revision changes.
    struct FrameCache {
        std::uint64_t revision = 0;
        Image image;
        Texture texture;
    };
    std::vector<FrameCache> frameCache_;
    Texture checker_;
    std::uint64_t celInfoRevision_ = 0;
    std::vector<std::vector<char>> celInfo_;

    bool propEditing_ = false;

    // Modal dialogs
    bool openNewModal_ = false;
    int newWidth_ = 64;
    int newHeight_ = 64;
    bool openCanvasModal_ = false;
    int canvasWidth_ = 0;
    int canvasHeight_ = 0;
    int canvasAnchor_ = 4;  // 3x3 grid, 4 = centre
    bool openImportSheetModal_ = false;
    Image importSheetImage_;
    std::string importSheetName_;
    int importFrameW_ = 0;
    int importFrameH_ = 0;
    bool openExportSheetModal_ = false;
    io::SheetOptions sheetOptions_;
    bool openUnsavedModal_ = false;
    std::function<void()> pendingAction_;
    bool openErrorModal_ = false;
    std::string errorText_;
    bool showShortcuts_ = false;
    bool showImGuiDemo_ = false;
    bool resetLayout_ = false;

    std::string status_;
    bool statusIsError_ = false;
    double statusTime_ = 0;
    std::string windowTitle_;
    bool quit_ = false;
};

}  // namespace sm::app
