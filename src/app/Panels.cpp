// Side panels: tools, colour, palette, properties (frame / layer / tags), preview.

#include "app/App.h"

#include "app/AppUtil.h"

#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>

namespace sm::app {

// ---------------------------------------------------------------- tools

void App::drawToolsPanel() {
    if (!ImGui::Begin("Tools")) {
        ImGui::End();
        return;
    }
    const float width = ImGui::GetContentRegionAvail().x;
    const float buttonW = width >= 200 ? (width - ImGui::GetStyle().ItemSpacing.x) * 0.5f : width;
    int column = 0;
    for (const ToolInfo& t : allTools()) {
        if (column == 1) ImGui::SameLine();
        const bool selected = tool_ == t.tool;
        if (selected) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(t.name, ImVec2(buttonW, 0))) tool_ = t.tool;
        if (selected) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("%s (%s)\n%s", t.name, ImGui::GetKeyName(t.key), t.help);
        if (buttonW < width) column = 1 - column;
    }

    ImGui::SeparatorText("Options");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderInt("##brush", &brushSize_, 1, 32, "Brush %d px");
    if (tool_ == Tool::Fill) ImGui::Checkbox("Contiguous", &fillContiguous_);
    if (tool_ == Tool::Rect || tool_ == Tool::Ellipse) ImGui::TextDisabled("Hold Ctrl to fill, Shift for 1:1");
    ImGui::Checkbox("Pixel grid", &showGrid_);
    ImGui::Checkbox("Show boxes", &showBoxes_);
    ImGui::End();
}

// ---------------------------------------------------------------- colour

void App::drawColorPanel() {
    if (!ImGui::Begin("Color")) {
        ImGui::End();
        return;
    }
    ImVec4 p = toVec4(primary_), s = toVec4(secondary_);
    const ImGuiColorEditFlags swatchFlags = ImGuiColorEditFlags_AlphaPreviewHalf | ImGuiColorEditFlags_NoTooltip;
    ImGui::ColorButton("##primarySwatch", p, swatchFlags, ImVec2(36, 36));
    ImGui::SameLine();
    ImGui::ColorButton("##secondarySwatch", s, swatchFlags, ImVec2(24, 24));
    ImGui::SameLine();
    if (ImGui::Button("Swap (X)")) std::swap(primary_, secondary_);

    const float w = std::min(ImGui::GetContentRegionAvail().x, 260.0f);
    ImGui::SetNextItemWidth(w);
    if (ImGui::ColorPicker4("##primary", &p.x,
                            ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf |
                                ImGuiColorEditFlags_PickerHueBar | ImGuiColorEditFlags_NoSidePreview |
                                ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHex))
        primary_ = fromVec4(p);
    ImGui::SetNextItemWidth(w);
    if (ImGui::ColorEdit4("Secondary", &s.x, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf))
        secondary_ = fromVec4(s);
    ImGui::End();
}

// ---------------------------------------------------------------- palette

void App::drawPalettePanel() {
    if (!ImGui::Begin("Palette")) {
        ImGui::End();
        return;
    }
    std::vector<Rgba>& pal = doc_->sprite().palette();

    if (ImGui::Button("+")) {
        doc_->snapshot("Add Palette Color");
        pal.push_back(primary_);
        paletteSel_ = int(pal.size()) - 1;
        doc_->markDirty();
    }
    ImGui::SetItemTooltip("Add the primary colour");
    ImGui::SameLine();
    ImGui::BeginDisabled(paletteSel_ < 0);
    if (ImGui::Button("-")) {
        doc_->snapshot("Remove Palette Color");
        pal.erase(pal.begin() + paletteSel_);
        paletteSel_ = std::min(paletteSel_, int(pal.size()) - 1);
        doc_->markDirty();
    }
    ImGui::SetItemTooltip("Remove the selected swatch");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Load")) importPaletteDialog();
    ImGui::SameLine();
    if (ImGui::Button("Save")) exportPaletteDialog();

    if (paletteSel_ >= 0 && paletteSel_ < int(pal.size())) {
        ImVec4 c = toVec4(pal[std::size_t(paletteSel_)]);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (propEdit(ImGui::ColorEdit4("##swatch", &c.x, ImGuiColorEditFlags_AlphaBar), "Edit Palette Color")) {
            pal[std::size_t(paletteSel_)] = fromVec4(c);
            doc_->markDirty();
        }
    }

    const float swatch = 22.0f;
    const ImGuiStyle& style = ImGui::GetStyle();
    const int perRow = std::max(1, int((ImGui::GetContentRegionAvail().x + style.ItemSpacing.x) / (swatch + style.ItemSpacing.x)));
    for (int i = 0; i < int(pal.size()); ++i) {
        if (i % perRow) ImGui::SameLine();
        ImGui::PushID(i);
        const ImVec4 col = toVec4(pal[std::size_t(i)]);
        if (ImGui::ColorButton("##sw", col, ImGuiColorEditFlags_AlphaPreviewHalf, ImVec2(swatch, swatch))) {
            primary_ = pal[std::size_t(i)];
            paletteSel_ = i;
        }
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) secondary_ = pal[std::size_t(i)];
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        if (i == paletteSel_) ImGui::GetWindowDrawList()->AddRect(a - ImVec2(2, 2), b + ImVec2(2, 2), IM_COL32_WHITE, 0.0f, 0, 2.0f);
        else if (pal[std::size_t(i)] == primary_) ImGui::GetWindowDrawList()->AddRect(a - ImVec2(1, 1), b + ImVec2(1, 1), IM_COL32(255, 255, 255, 140));
        ImGui::PopID();
    }
    ImGui::End();
}

// ---------------------------------------------------------------- properties

void App::drawPropertiesPanel() {
    if (!ImGui::Begin("Properties")) {
        ImGui::End();
        return;
    }
    Sprite& s = doc_->sprite();
    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.58f);

    // ---- Frame
    const std::string frameHeader = "Frame " + std::to_string(frame_ + 1) + "###frame";
    if (ImGui::CollapsingHeader(frameHeader.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        Frame& f = s.frame(frame_);
        int duration = f.durationMs;
        if (propEdit(ImGui::DragInt("Duration (ms)", &duration, 1.0f, 1, 10000), "Frame Duration")) {
            f.durationMs = std::max(1, duration);
            doc_->markDirty();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%.1f fps", 1000.0 / std::max(1, f.durationMs));
        int pivot[2] = {f.pivot.x, f.pivot.y};
        if (propEdit(ImGui::InputInt2("Pivot", pivot), "Set Pivot")) {
            f.pivot = {pivot[0], pivot[1]};
            doc_->markDirty();
        }

        auto boxList = [&](const char* title, std::vector<Box>& boxes, ImU32 color, const char* undoLabel) {
            ImGui::PushID(title);
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::SeparatorText(title);
            ImGui::PopStyleColor();
            int removeIndex = -1;
            for (int i = 0; i < int(boxes.size()); ++i) {
                ImGui::PushID(i);
                Box& b = boxes[std::size_t(i)];
                int v[4] = {b.x, b.y, b.w, b.h};
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
                if (propEdit(ImGui::InputInt4("##box", v), undoLabel)) {
                    b = Box{v[0], v[1], std::max(1, v[2]), std::max(1, v[3])};
                    doc_->markDirty();
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("x, y, width, height");
                ImGui::SameLine();
                if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0))) removeIndex = i;
                ImGui::PopID();
            }
            if (boxes.empty()) ImGui::TextDisabled("none - drag on the canvas with the tool");
            if (removeIndex >= 0) {
                doc_->snapshot("Delete Box");
                boxes.erase(boxes.begin() + removeIndex);
                doc_->markDirty();
            }
            ImGui::PopID();
        };
        boxList("Hitboxes", f.hitboxes, kHitboxColor, "Edit Hitbox");
        boxList("Hurtboxes", f.hurtboxes, kHurtboxColor, "Edit Hurtbox");
        ImGui::BeginDisabled(frame_ == 0);
        if (ImGui::Button("Copy boxes + pivot from previous frame")) copyBoxesFromPrevious();
        ImGui::EndDisabled();
    }

    // ---- Layer
    const std::string layerHeader = "Layer: " + s.layer(layer_).name + "###layer";
    if (ImGui::CollapsingHeader(layerHeader.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        Layer& l = s.layer(layer_);
        std::string name = l.name;
        if (propEdit(ImGui::InputText("Name", &name), "Rename Layer")) {
            l.name = name;
            doc_->markDirty();
        }
        int opacity = l.opacity;
        if (propEdit(ImGui::SliderInt("Opacity", &opacity, 0, 255), "Layer Opacity")) {
            l.opacity = std::uint8_t(opacity);
            doc_->markDirty();
        }
        bool visible = l.visible, locked = l.locked;
        if (propEdit(ImGui::Checkbox("Visible", &visible), "Layer Visibility")) {
            l.visible = visible;
            doc_->markDirty();
        }
        ImGui::SameLine();
        if (propEdit(ImGui::Checkbox("Locked", &locked), "Lock Layer")) {
            l.locked = locked;
            doc_->markDirty();
        }
    }

    // ---- Animation tags
    if (ImGui::CollapsingHeader("Animation Tags", ImGuiTreeNodeFlags_DefaultOpen)) {
        std::vector<Tag>& tags = s.tags();
        int removeIndex = -1;
        static const char* const kDirections[] = {"Forward", "Reverse", "Ping-pong"};
        if (!tags.empty() && ImGui::BeginTable("tags", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
            ImGui::TableSetupColumn("From", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("To", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Loop", ImGuiTableColumnFlags_WidthStretch, 1.6f);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
            ImGui::TableHeadersRow();
            for (int i = 0; i < int(tags.size()); ++i) {
                Tag& t = tags[std::size_t(i)];
                ImGui::PushID(i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-FLT_MIN);
                std::string name = t.name;
                if (propEdit(ImGui::InputText("##name", &name), "Rename Tag")) { t.name = name; doc_->markDirty(); }
                // Frames are shown 1-based like the timeline.
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-FLT_MIN);
                int from = t.from + 1;
                if (propEdit(ImGui::DragInt("##from", &from, 0.1f, 1, s.frameCount()), "Edit Tag")) {
                    t.from = std::clamp(from - 1, 0, s.frameCount() - 1);
                    t.to = std::max(t.to, t.from);
                    doc_->markDirty();
                }
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-FLT_MIN);
                int to = t.to + 1;
                if (propEdit(ImGui::DragInt("##to", &to, 0.1f, 1, s.frameCount()), "Edit Tag")) {
                    t.to = std::clamp(to - 1, t.from, s.frameCount() - 1);
                    doc_->markDirty();
                }
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-FLT_MIN);
                int dir = int(t.direction);
                if (propEdit(ImGui::Combo("##dir", &dir, kDirections, 3), "Edit Tag")) {
                    t.direction = Direction(dir);
                    doc_->markDirty();
                }
                ImGui::TableNextColumn();
                if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0))) removeIndex = i;
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (removeIndex >= 0) {
            doc_->snapshot("Delete Tag");
            tags.erase(tags.begin() + removeIndex);
            doc_->markDirty();
            clampSelection();
        }
        if (ImGui::Button("Add tag at current frame")) {
            doc_->snapshot("Add Tag");
            tags.push_back(Tag{"anim" + std::to_string(tags.size() + 1), frame_, frame_, Direction::Forward});
            doc_->markDirty();
        }
    }

    // ---- Sprite
    if (ImGui::CollapsingHeader("Sprite")) {
        ImGui::Text("Size: %d x %d", s.width(), s.height());
        ImGui::Text("%d layers, %d frames", s.layerCount(), s.frameCount());
        int total = 0;
        for (int f = 0; f < s.frameCount(); ++f) total += s.frame(f).durationMs;
        ImGui::Text("Total duration: %d ms", total);
        if (ImGui::Button("Canvas size...")) {
            canvasWidth_ = s.width();
            canvasHeight_ = s.height();
            openCanvasModal_ = true;
        }
    }
    ImGui::PopItemWidth();
    ImGui::End();
}

// ---------------------------------------------------------------- preview

void App::drawPreviewPanel() {
    if (!ImGui::Begin("Preview")) {
        ImGui::End();
        return;
    }
    const Sprite& s = doc_->sprite();

    if (ImGui::Button(playing_ ? "Stop" : "Play", ImVec2(60, 0))) togglePlay();
    ImGui::SameLine();
    const char* current = playTag_ < 0 ? "All frames" : s.tags()[std::size_t(playTag_)].name.c_str();
    ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x));
    if (ImGui::BeginCombo("##tag", current)) {
        if (ImGui::Selectable("All frames", playTag_ < 0)) playTag_ = -1;
        for (int i = 0; i < int(s.tags().size()); ++i) {
            ImGui::PushID(i);
            if (ImGui::Selectable(s.tags()[std::size_t(i)].name.c_str(), playTag_ == i)) {
                playTag_ = i;
                frame_ = s.tags()[std::size_t(i)].from;
                playAccumMs_ = 0;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (avail.x > 4 && avail.y > 4) {
        const float fit = std::min(avail.x / float(s.width()), avail.y / float(s.height()));
        const float scale = fit >= 1.0f ? std::floor(fit) : fit;
        const ImVec2 size(float(s.width()) * scale, float(s.height()) * scale);
        const ImVec2 pos = ImGui::GetCursorScreenPos() + ImVec2(std::floor((avail.x - size.x) * 0.5f), std::floor((avail.y - size.y) * 0.5f));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(pos, pos + size, IM_COL32(70, 70, 80, 255));
        const ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
        if (pio.DrawCallback_SetSamplerNearest) dl->AddCallback(pio.DrawCallback_SetSamplerNearest, nullptr);
        dl->AddImage(frameTexture(frame_).id(), pos, pos + size);
        if (pio.DrawCallback_SetSamplerLinear) dl->AddCallback(pio.DrawCallback_SetSamplerLinear, nullptr);
        if (showBoxes_) {
            const Frame& f = s.frame(frame_);
            auto outline = [&](const Box& b, ImU32 col) {
                dl->AddRect(pos + ImVec2(float(b.x), float(b.y)) * scale,
                            pos + ImVec2(float(b.x + b.w), float(b.y + b.h)) * scale, col);
            };
            for (const Box& b : f.hurtboxes) outline(b, kHurtboxColor);
            for (const Box& b : f.hitboxes) outline(b, kHitboxColor);
        }
        ImGui::Dummy(avail);
    }
    ImGui::End();
}

}  // namespace sm::app
