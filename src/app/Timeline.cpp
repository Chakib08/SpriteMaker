// Timeline: layers x frames grid, frame/layer operations, tags row, playback.

#include "app/App.h"

#include "app/AppUtil.h"

#include <algorithm>
#include <string>

namespace sm::app {

namespace {

bool toolbarButton(const char* label, const char* tooltip, bool enabled = true) {
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::Button(label);
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::SameLine();
    return pressed;
}

ImU32 tagColor(int index) {
    static const ImU32 colors[] = {IM_COL32(230, 120, 40, 255), IM_COL32(70, 170, 90, 255), IM_COL32(80, 130, 230, 255),
                                   IM_COL32(190, 80, 200, 255), IM_COL32(220, 190, 50, 255), IM_COL32(60, 190, 200, 255)};
    return colors[index % 6];
}

}  // namespace

void App::drawTimelinePanel() {
    if (!ImGui::Begin("Timeline")) {
        ImGui::End();
        return;
    }
    Sprite& s = doc_->sprite();
    const int lc = s.layerCount(), fc = s.frameCount();

    // ---- toolbar
    if (toolbarButton(playing_ ? "Stop" : "Play", "Play / stop (Enter)")) togglePlay();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (toolbarButton("+Layer", "New layer above (Shift+N)")) addLayer();
    if (toolbarButton("-Layer", "Delete layer", lc > 1)) removeLayer();
    if (toolbarButton("Up", "Move layer up", layer_ < lc - 1)) moveLayer(+1);
    if (toolbarButton("Down", "Move layer down", layer_ > 0)) moveLayer(-1);
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (toolbarButton("+Frame", "New empty frame after this one (Alt+B)")) addFrame(false);
    if (toolbarButton("Dup", "Duplicate this frame (Alt+N)")) addFrame(true);
    if (toolbarButton("-Frame", "Delete frame", fc > 1)) removeFrame();
    if (toolbarButton("<<", "Move frame left", frame_ > 0)) moveFrame(-1);
    if (toolbarButton(">>", "Move frame right", frame_ < fc - 1)) moveFrame(+1);
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::Checkbox("Onion skin", &onionSkin_);
    if (onionSkin_) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70);
        ImGui::SliderInt("##before", &onionBefore_, 0, 4, "-%d");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70);
        ImGui::SliderInt("##after", &onionAfter_, 0, 4, "+%d");
    }

    // ---- grid
    const float cellW = std::max(26.0f, ImGui::GetFrameHeight() * 1.3f);
    const float rowH = ImGui::GetFrameHeight();
    const int columns = std::min(fc + 1, 512);  // Dear ImGui tables support up to 512 columns
    const ImGuiTableFlags flags = ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV |
                                  ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
    if (ImGui::BeginTable("timeline", columns, flags)) {
        ImGui::TableSetupScrollFreeze(1, 2);
        ImGui::TableSetupColumn("Layers", ImGuiTableColumnFlags_WidthFixed, 190.0f);
        for (int f = 0; f + 1 < columns; ++f) ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, cellW);

        // Frame numbers.
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers, rowH);
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("Frames");
        for (int f = 0; f + 1 < columns; ++f) {
            ImGui::TableSetColumnIndex(f + 1);
            ImGui::PushID(f);
            const std::string label = std::to_string(f + 1);
            if (ImGui::Selectable(label.c_str(), f == frame_, 0, ImVec2(cellW, rowH))) selectFrame(f);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Frame %d - %d ms", f + 1, s.frame(f).durationMs);
            ImGui::PopID();
        }

        // Tags row.
        ImGui::TableNextRow(0, rowH * 0.8f);
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("Tags");
        for (int f = 0; f + 1 < columns; ++f) {
            ImGui::TableSetColumnIndex(f + 1);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            for (int t = 0; t < int(s.tags().size()); ++t) {
                const Tag& tag = s.tags()[std::size_t(t)];
                if (f < tag.from || f > tag.to) continue;
                const float pad = 2.0f;
                const float x0 = p.x - (f > tag.from ? ImGui::GetStyle().CellPadding.x * 2 : -pad);
                const float x1 = p.x + cellW + (f < tag.to ? ImGui::GetStyle().CellPadding.x : -pad);
                dl->AddRectFilled(ImVec2(x0, p.y + 2), ImVec2(x1, p.y + rowH * 0.8f - 2), tagColor(t), f == tag.from ? 3.0f : 0.0f);
                if (f == tag.from) {
                    // Let the label run across the tag's frames (cells clip to themselves by default).
                    const float spanEnd = p.x + float(tag.to - tag.from + 1) * (cellW + ImGui::GetStyle().CellPadding.x * 2);
                    const float windowRight = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x;
                    dl->PushClipRect(ImVec2(p.x, p.y), ImVec2(std::min(spanEnd, windowRight), p.y + rowH), false);
                    dl->AddText(ImVec2(p.x + 3, p.y + 1), IM_COL32_WHITE, tag.name.c_str());
                    dl->PopClipRect();
                }
                break;  // first tag wins when ranges overlap
            }
        }

        // Layers, top layer first.
        for (int l = lc - 1; l >= 0; --l) {
            ImGui::PushID(l);
            ImGui::TableNextRow(0, rowH);
            ImGui::TableSetColumnIndex(0);
            Layer& layer = s.layer(l);
            bool visible = layer.visible;
            if (propEdit(ImGui::Checkbox("##vis", &visible), "Layer Visibility")) {
                layer.visible = visible;
                doc_->markDirty();
            }
            ImGui::SetItemTooltip("Visible");
            ImGui::SameLine();
            bool locked = layer.locked;
            if (propEdit(ImGui::Checkbox("##lock", &locked), "Lock Layer")) {
                layer.locked = locked;
                doc_->markDirty();
            }
            ImGui::SetItemTooltip("Locked");
            ImGui::SameLine();
            const std::string name = layer.name + (layer.locked ? " (locked)" : "");
            if (ImGui::Selectable(name.c_str(), l == layer_)) selectLayer(l);

            for (int f = 0; f + 1 < columns; ++f) {
                ImGui::TableSetColumnIndex(f + 1);
                ImGui::PushID(f);
                const bool selected = l == layer_ && f == frame_;
                if (f == frame_ && !selected)
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, IM_COL32(255, 255, 255, 18));
                const ImVec2 p = ImGui::GetCursorScreenPos();
                if (ImGui::Selectable("##cel", selected, 0, ImVec2(cellW, rowH))) {
                    selectLayer(l);
                    selectFrame(f);
                }
                const ImVec2 c = p + ImVec2(cellW * 0.5f, rowH * 0.5f);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                if (celHasContent(l, f)) dl->AddCircleFilled(c, rowH * 0.22f, IM_COL32(220, 220, 230, 255));
                else dl->AddCircle(c, rowH * 0.18f, IM_COL32(140, 140, 150, 160));
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

}  // namespace sm::app
