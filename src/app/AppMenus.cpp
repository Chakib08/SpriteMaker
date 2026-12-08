#include "app/App.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace sm::app {

void App::drawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) return;

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New...", "Ctrl+N")) openNewModal_ = true;
        if (ImGui::MenuItem("Open...", "Ctrl+O")) openDialog();
        ImGui::Separator();
        if (ImGui::MenuItem("Save", "Ctrl+S")) save();
        if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S")) saveAs();
        ImGui::Separator();
        if (ImGui::MenuItem("Import Image as Layer...")) importImageAsLayerDialog();
        if (ImGui::MenuItem("Export Frame as PNG...")) exportFrameDialog();
        if (ImGui::MenuItem("Export Sprite Sheet...", "Ctrl+E")) openExportSheetModal_ = true;
        ImGui::Separator();
        if (ImGui::MenuItem("Load Palette (.hex)...")) importPaletteDialog();
        if (ImGui::MenuItem("Save Palette (.hex)...")) exportPaletteDialog();
        ImGui::Separator();
        if (ImGui::MenuItem("Quit", "Ctrl+Q")) confirmDiscard([this] { quit_ = true; });
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit")) {
        const History& h = doc_->history();
        const std::string undoText = h.canUndo() ? "Undo " + h.undoLabel() : "Undo";
        const std::string redoText = h.canRedo() ? "Redo " + h.redoLabel() : "Redo";
        if (ImGui::MenuItem(undoText.c_str(), "Ctrl+Z", false, h.canUndo())) undo();
        if (ImGui::MenuItem(redoText.c_str(), "Ctrl+Y", false, h.canRedo())) redo();
        ImGui::Separator();
        if (ImGui::MenuItem("Flip Cel Horizontally")) flipCel(true);
        if (ImGui::MenuItem("Flip Cel Vertically")) flipCel(false);
        if (ImGui::MenuItem("Clear Cel")) clearCel();
        ImGui::Separator();
        if (ImGui::MenuItem("Swap Colors", "X")) std::swap(primary_, secondary_);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Sprite")) {
        if (ImGui::MenuItem("Canvas Size...")) {
            canvasWidth_ = doc_->sprite().width();
            canvasHeight_ = doc_->sprite().height();
            openCanvasModal_ = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("New Layer", "Shift+N")) addLayer();
        if (ImGui::MenuItem("Delete Layer")) removeLayer();
        ImGui::Separator();
        if (ImGui::MenuItem("New Frame (duplicate)", "Alt+N")) addFrame(true);
        if (ImGui::MenuItem("New Empty Frame", "Alt+B")) addFrame(false);
        if (ImGui::MenuItem("Delete Frame")) removeFrame();
        if (ImGui::MenuItem("Copy Boxes from Previous Frame")) copyBoxesFromPrevious();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Pixel Grid", "Ctrl+G", &showGrid_);
        ImGui::MenuItem("Hit/Hurt Boxes and Pivot", nullptr, &showBoxes_);
        ImGui::MenuItem("Onion Skin", nullptr, &onionSkin_);
        ImGui::Separator();
        if (ImGui::MenuItem("Zoom In", "+")) zoomStep(+1);
        if (ImGui::MenuItem("Zoom Out", "-")) zoomStep(-1);
        if (ImGui::MenuItem("Fit to Window", "Ctrl+0")) requestFit();
        ImGui::Separator();
        if (ImGui::MenuItem("Reset Panel Layout")) resetLayout_ = true;
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("Keyboard Shortcuts")) showShortcuts_ = true;
        if (ImGui::MenuItem("Load Demo Sprite")) loadDemoSprite();
        ImGui::MenuItem("Dear ImGui Demo", nullptr, &showImGuiDemo_);
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

void App::drawModals() {
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    auto open = [](bool& flag, const char* id) {
        if (flag) {
            ImGui::OpenPopup(id);
            flag = false;
        }
    };
    const ImVec2 buttonSize(110, 0);

    // ---- New sprite
    open(openNewModal_, "New Sprite");
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("New Sprite", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputInt("Width", &newWidth_);
        ImGui::InputInt("Height", &newHeight_);
        newWidth_ = std::clamp(newWidth_, 1, 4096);
        newHeight_ = std::clamp(newHeight_, 1, 4096);
        ImGui::TextDisabled("Presets:");
        for (int size : {16, 32, 48, 64, 96, 128, 256}) {
            ImGui::SameLine();
            if (ImGui::SmallButton(std::to_string(size).c_str())) newWidth_ = newHeight_ = size;
        }
        ImGui::Separator();
        if (ImGui::Button("Create", buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
            ImGui::CloseCurrentPopup();
            confirmDiscard([this, w = newWidth_, h = newHeight_] { newSprite(w, h); });
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // ---- Canvas size
    open(openCanvasModal_, "Canvas Size");
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Canvas Size", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputInt("Width", &canvasWidth_);
        ImGui::InputInt("Height", &canvasHeight_);
        canvasWidth_ = std::clamp(canvasWidth_, 1, 4096);
        canvasHeight_ = std::clamp(canvasHeight_, 1, 4096);
        ImGui::TextUnformatted("Anchor (where existing pixels stay):");
        for (int i = 0; i < 9; ++i) {
            if (i % 3) ImGui::SameLine();
            ImGui::PushID(i);
            if (ImGui::Selectable(i == canvasAnchor_ ? "[X]" : "[ ]", i == canvasAnchor_, 0, ImVec2(28, 20)))
                canvasAnchor_ = i;
            ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::Button("Apply", buttonSize)) {
            const Sprite& s = doc_->sprite();
            const int dx = canvasWidth_ - s.width(), dy = canvasHeight_ - s.height();
            const int ax = canvasAnchor_ % 3, ay = canvasAnchor_ / 3;
            const int ox = ax == 0 ? 0 : ax == 1 ? dx / 2 : dx;
            const int oy = ay == 0 ? 0 : ay == 1 ? dy / 2 : dy;
            doc_->snapshot("Canvas Size");
            doc_->sprite().resizeCanvas(canvasWidth_, canvasHeight_, ox, oy);
            doc_->markDirty();
            frameCache_.clear();
            requestFit();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // ---- Import sprite sheet
    open(openImportSheetModal_, "Import Sprite Sheet");
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Import Sprite Sheet", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s is %d x %d px.", importSheetName_.c_str(), importSheetImage_.width(), importSheetImage_.height());
        ImGui::TextUnformatted("Split it into frames of:");
        ImGui::InputInt("Frame width", &importFrameW_);
        ImGui::InputInt("Frame height", &importFrameH_);
        importFrameW_ = std::clamp(importFrameW_, 1, std::max(1, importSheetImage_.width()));
        importFrameH_ = std::clamp(importFrameH_, 1, std::max(1, importSheetImage_.height()));
        const int cells = (importSheetImage_.width() / importFrameW_) * (importSheetImage_.height() / importFrameH_);
        ImGui::TextDisabled("Up to %d frames (empty trailing cells are dropped)", cells);
        ImGui::Separator();
        auto finish = [this](bool split) {
            ImGui::CloseCurrentPopup();
            std::string err;
            std::optional<Sprite> s;
            if (split) {
                s = io::spriteFromSheet(importSheetImage_, importFrameW_, importFrameH_, &err);
            } else {
                s.emplace(importSheetImage_.width(), importSheetImage_.height());
                s->cel(0, 0) = importSheetImage_;
            }
            importSheetImage_ = Image();
            if (!s) return showError(err);
            setDocument(std::make_unique<Document>(std::move(*s)));
            setStatus("Imported " + importSheetName_);
        };
        if (ImGui::Button("Split into frames", ImVec2(150, 0))) finish(true);
        ImGui::SameLine();
        if (ImGui::Button("Single image", ImVec2(150, 0))) finish(false);
        ImGui::SameLine();
        if (ImGui::Button("Cancel", buttonSize)) {
            importSheetImage_ = Image();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // ---- Export sprite sheet
    open(openExportSheetModal_, "Export Sprite Sheet");
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Export Sprite Sheet", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputInt("Columns (0 = auto)", &sheetOptions_.columns);
        ImGui::InputInt("Padding", &sheetOptions_.padding);
        sheetOptions_.columns = std::clamp(sheetOptions_.columns, 0, 1024);
        sheetOptions_.padding = std::clamp(sheetOptions_.padding, 0, 64);
        const auto layout = io::computeSheetLayout(doc_->sprite(), sheetOptions_);
        ImGui::Text("Sheet: %d x %d px, %d x %d frames", layout.width, layout.height, layout.columns, layout.rows);
        ImGui::TextDisabled("Writes NAME.png and NAME.json (frames, durations,\npivots, hit/hurt boxes, tags).");
        ImGui::Separator();
        if (ImGui::Button("Export...", buttonSize)) {
            ImGui::CloseCurrentPopup();
            exportSheetDialog();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // ---- Unsaved changes
    open(openUnsavedModal_, "Unsaved Changes");
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Unsaved Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Save changes to %s?", doc_->displayName().c_str());
        ImGui::Separator();
        if (ImGui::Button("Save", buttonSize)) {
            ImGui::CloseCurrentPopup();
            save(std::exchange(pendingAction_, nullptr));
        }
        ImGui::SameLine();
        if (ImGui::Button("Don't Save", buttonSize)) {
            ImGui::CloseCurrentPopup();
            doc_->markClean();
            if (auto action = std::exchange(pendingAction_, nullptr)) action();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ImGui::CloseCurrentPopup();
            pendingAction_ = nullptr;
        }
        ImGui::EndPopup();
    }

    // ---- Error
    open(openErrorModal_, "Error");
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Error", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(errorText_.c_str());
        if (ImGui::Button("OK", buttonSize) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // ---- Shortcuts reference (non-modal)
    if (showShortcuts_) {
        ImGui::SetNextWindowSize(ImVec2(460, 520), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Keyboard Shortcuts", &showShortcuts_)) {
            static const char* const rows[][2] = {
                {"B / E / G / I", "Pencil / Eraser / Fill / Eyedropper"},
                {"L / U / O", "Line / Rectangle / Ellipse"},
                {"H / J / P", "Hitbox / Hurtbox / Pivot"},
                {"Alt + click", "Pick colour with any drawing tool"},
                {"Right mouse", "Draw with the secondary colour"},
                {"Shift (shapes)", "Constrain: 45-degree line, square, circle"},
                {"Ctrl (rect/ellipse)", "Filled shape"},
                {"X", "Swap primary / secondary colour"},
                {"[ / ]", "Brush size"},
                {"Mouse wheel, + / -", "Zoom"},
                {"Middle drag, Space + drag", "Pan"},
                {"Ctrl+0", "Fit canvas to window"},
                {"Left/Right or , / .", "Previous / next frame"},
                {"Up / Down", "Layer above / below"},
                {"Enter", "Play / stop animation"},
                {"Alt+N / Alt+B", "Duplicate frame / new empty frame"},
                {"Shift+N", "New layer"},
                {"Ctrl+Z / Ctrl+Y", "Undo / redo"},
                {"Ctrl+S / Ctrl+Shift+S", "Save / save as"},
                {"Ctrl+E", "Export sprite sheet"},
                {"Ctrl+G", "Toggle pixel grid"},
                {"Esc", "Cancel the current stroke"},
            };
            if (ImGui::BeginTable("keys", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
                for (const auto& r : rows) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(r[0]);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(r[1]);
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }
}

}  // namespace sm::app
