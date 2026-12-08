// Canvas panel: view transform (zoom/pan), tool input, and overlays.

#include "app/App.h"

#include "app/AppUtil.h"
#include "core/Draw.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace sm::app {

namespace {

constexpr std::array<float, 17> kZoomLevels = {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32, 40, 48, 64, 96};

Image makeChecker(int w, int h) {
    // Checker cells measured in sprite pixels, so they scale with the zoom like Aseprite's.
    const int cell = std::clamp(std::min(w, h) / 16, 1, 16);
    const Rgba light = makeRgba(204, 204, 204), dark = makeRgba(160, 160, 160);
    Image img(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) img.set(x, y, ((x / cell + y / cell) & 1) ? dark : light);
    return img;
}

bool isPaintTool(Tool t) {
    return t == Tool::Pencil || t == Tool::Eraser || t == Tool::Fill || t == Tool::Line || t == Tool::Rect ||
           t == Tool::Ellipse;
}

// Next zoom level up (direction > 0) or down. Below 100% it halves, down to 25%.
float nextZoomLevel(float zoom, int direction) {
    if (direction > 0) {
        for (float z : kZoomLevels)
            if (z > zoom + 0.001f) return z;
        return zoom;
    }
    float next = zoom <= 1.0f ? std::max(0.25f, zoom / 2) : 1.0f;
    for (float z : kZoomLevels)
        if (z < zoom - 0.001f) next = z;
    return next;
}

}  // namespace

void App::zoomStep(int direction) {
    const float next = nextZoomLevel(zoom_, direction);
    pan_ = pan_ * (next / zoom_);  // keyboard zoom keeps the canvas centre fixed
    zoom_ = next;
}

void App::zoomAt(ImVec2 screenPos, float newZoom, ImVec2 canvasCenter) {
    const Sprite& s = doc_->sprite();
    const ImVec2 half(float(s.width()) * 0.5f, float(s.height()) * 0.5f);
    // Sprite-space point under the cursor stays under the cursor.
    const ImVec2 topLeft = canvasCenter + pan_ - half * zoom_;
    const ImVec2 spritePos = (screenPos - topLeft) / zoom_;
    const ImVec2 newTopLeft = screenPos - spritePos * newZoom;
    pan_ = newTopLeft - canvasCenter + half * newZoom;
    zoom_ = newZoom;
}

Point App::constrain(Point from, Point to) const {
    const int dx = to.x - from.x, dy = to.y - from.y;
    if (tool_ == Tool::Line) {
        const int adx = std::abs(dx), ady = std::abs(dy);
        if (adx > 2 * ady) return {to.x, from.y};
        if (ady > 2 * adx) return {from.x, to.y};
        const int d = std::max(adx, ady);
        return {from.x + (dx < 0 ? -d : d), from.y + (dy < 0 ? -d : d)};
    }
    const int d = std::max(std::abs(dx), std::abs(dy));
    return {from.x + (dx < 0 ? -d : d), from.y + (dy < 0 ? -d : d)};
}

void App::pickColor(Point p, int button) {
    const Sprite& s = doc_->sprite();
    if (p.x < 0 || p.y < 0 || p.x >= s.width() || p.y >= s.height()) return;
    frameTexture(frame_);  // make sure the composite is current
    const Rgba c = frameCache_[std::size_t(frame_)].image.get(p.x, p.y);
    (button == ImGuiMouseButton_Right ? secondary_ : primary_) = c;
}

// ---------------------------------------------------------------- tool strokes

void App::toolBegin(Point p, int button) {
    if (playing_) playing_ = false;
    strokeButton_ = button;
    strokeStart_ = strokeLast_ = p;
    strokeColor_ = button == ImGuiMouseButton_Right ? secondary_ : primary_;
    const ImGuiIO& io = ImGui::GetIO();

    if (tool_ == Tool::Eyedropper || (io.KeyAlt && isPaintTool(tool_))) {
        pickColor(p, button);
        stroking_ = tool_ == Tool::Eyedropper;  // eyedropper keeps sampling while dragging
        return;
    }
    if (tool_ == Tool::Hitbox || tool_ == Tool::Hurtbox) {
        boxPreview_ = draw::boxFromCorners(p, p);
        stroking_ = true;
        return;
    }
    if (tool_ == Tool::Pivot) {
        pivotPreview_ = p;
        stroking_ = true;
        return;
    }

    if (!layerEditable(true)) return;
    doc_->beginCelEdit(layer_, frame_);
    Image& cel = doc_->sprite().cel(layer_, frame_);
    switch (tool_) {
        case Tool::Fill:
            draw::floodFill(cel, p.x, p.y, strokeColor_, fillContiguous_);
            doc_->endCelEdit("Fill");
            return;
        case Tool::Pencil: draw::dab(cel, p.x, p.y, strokeColor_, brushSize_); break;
        case Tool::Eraser: draw::dab(cel, p.x, p.y, kTransparent, brushSize_); break;
        default: break;  // shapes draw on move
    }
    stroking_ = true;
    toolMove(p);
    doc_->touch();
}

void App::toolMove(Point p) {
    const ImGuiIO& io = ImGui::GetIO();
    switch (tool_) {
        case Tool::Eyedropper: pickColor(p, strokeButton_); break;
        case Tool::Hitbox:
        case Tool::Hurtbox: boxPreview_ = draw::boxFromCorners(strokeStart_, p); break;
        case Tool::Pivot: pivotPreview_ = p; break;
        case Tool::Pencil:
        case Tool::Eraser:
            if (!(p == strokeLast_)) {
                draw::line(doc_->sprite().cel(layer_, frame_), strokeLast_, p,
                           tool_ == Tool::Eraser ? kTransparent : strokeColor_, brushSize_);
                doc_->touch();
            }
            break;
        case Tool::Line:
        case Tool::Rect:
        case Tool::Ellipse: {
            const Image* base = doc_->celEditBase();
            if (!base) break;
            Image& cel = doc_->sprite().cel(layer_, frame_);
            cel = *base;
            const Point end = io.KeyShift ? constrain(strokeStart_, p) : p;
            if (tool_ == Tool::Line) draw::line(cel, strokeStart_, end, strokeColor_, brushSize_);
            else if (tool_ == Tool::Rect) draw::rect(cel, strokeStart_, end, strokeColor_, brushSize_, io.KeyCtrl);
            else draw::ellipse(cel, strokeStart_, end, strokeColor_, io.KeyCtrl);
            doc_->touch();
            break;
        }
        case Tool::Fill: break;
    }
    strokeLast_ = p;
}

void App::toolEnd() {
    if (!stroking_) return;
    stroking_ = false;
    Sprite& s = doc_->sprite();
    switch (tool_) {
        case Tool::Hitbox:
        case Tool::Hurtbox: {
            doc_->snapshot(tool_ == Tool::Hitbox ? "Add Hitbox" : "Add Hurtbox");
            auto& list = tool_ == Tool::Hitbox ? s.frame(frame_).hitboxes : s.frame(frame_).hurtboxes;
            list.push_back(boxPreview_);
            doc_->markDirty();
            break;
        }
        case Tool::Pivot:
            if (!(s.frame(frame_).pivot == pivotPreview_)) {
                doc_->snapshot("Set Pivot");
                s.frame(frame_).pivot = pivotPreview_;
                doc_->markDirty();
            }
            break;
        case Tool::Eyedropper: break;
        default: doc_->endCelEdit(toolInfo(tool_).name); break;
    }
}

void App::toolCancel() {
    stroking_ = false;
    if (doc_->celEditActive()) doc_->cancelCelEdit();
}

// ---------------------------------------------------------------- panel

void App::drawCanvasPanel() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    const bool visible = ImGui::Begin("Canvas", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (!visible) {
        hoverOnCanvas_ = false;
        ImGui::End();
        return;
    }

    const Sprite& s = doc_->sprite();
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const ImVec2 size(std::max(avail.x, 1.0f), std::max(avail.y, 1.0f));
    const ImVec2 center = origin + size * 0.5f;

    if (fitFrames_ > 0 && size.x > 8 && size.y > 8) {
        const float fit = std::min(size.x * 0.9f / float(s.width()), size.y * 0.9f / float(s.height()));
        float z = fit;
        if (fit >= 1.0f) {
            z = 1.0f;
            for (float level : kZoomLevels)
                if (level <= fit) z = level;
        }
        zoom_ = z;
        pan_ = ImVec2(0, 0);
        --fitFrames_;
    }

    ImGui::InvisibleButton("##canvas", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                               ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();

    // ---- view navigation
    if (hovered && io.MouseWheel != 0.0f) zoomAt(io.MousePos, nextZoomLevel(zoom_, io.MouseWheel > 0 ? 1 : -1), center);
    const bool spaceHeld = ImGui::IsKeyDown(ImGuiKey_Space) && !io.WantTextInput;
    if (active && !stroking_ &&
        (ImGui::IsMouseDown(ImGuiMouseButton_Middle) || (spaceHeld && ImGui::IsMouseDown(ImGuiMouseButton_Left))))
        pan_ += io.MouseDelta;

    const ImVec2 spriteSize(float(s.width()) * zoom_, float(s.height()) * zoom_);
    ImVec2 topLeft = center + pan_ - spriteSize * 0.5f;
    topLeft = ImVec2(std::floor(topLeft.x), std::floor(topLeft.y));  // keep pixels crisp
    const ImVec2 bottomRight = topLeft + spriteSize;

    const Point px{int(std::floor((io.MousePos.x - topLeft.x) / zoom_)),
                   int(std::floor((io.MousePos.y - topLeft.y) / zoom_))};
    hoverPx_ = px;
    hoverOnCanvas_ = hovered && px.x >= 0 && px.y >= 0 && px.x < s.width() && px.y < s.height();

    // ---- tool input
    if (hovered && !spaceHeld && !stroking_) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) toolBegin(px, ImGuiMouseButton_Left);
        else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) toolBegin(px, ImGuiMouseButton_Right);
    }
    if (stroking_) {
        if (ImGui::IsMouseDown(strokeButton_)) toolMove(px);
        else toolEnd();
    }

    // ---- drawing
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(origin, origin + size, true);
    dl->AddRectFilled(origin, origin + size, IM_COL32(48, 48, 56, 255));

    if (checker_.width() != s.width() || checker_.height() != s.height())
        checker_.upload(renderer_, makeChecker(s.width(), s.height()));

    const ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
    if (pio.DrawCallback_SetSamplerNearest) dl->AddCallback(pio.DrawCallback_SetSamplerNearest, nullptr);
    dl->AddImage(checker_.id(), topLeft, bottomRight);
    if (onionSkin_ && !playing_) {
        for (int i = onionBefore_; i >= 1; --i)
            if (frame_ - i >= 0)
                dl->AddImage(frameTexture(frame_ - i).id(), topLeft, bottomRight, ImVec2(0, 0), ImVec2(1, 1),
                             IM_COL32(255, 120, 120, 90 / i));
        for (int i = onionAfter_; i >= 1; --i)
            if (frame_ + i < s.frameCount())
                dl->AddImage(frameTexture(frame_ + i).id(), topLeft, bottomRight, ImVec2(0, 0), ImVec2(1, 1),
                             IM_COL32(120, 160, 255, 90 / i));
    }
    dl->AddImage(frameTexture(frame_).id(), topLeft, bottomRight);
    if (pio.DrawCallback_SetSamplerLinear) dl->AddCallback(pio.DrawCallback_SetSamplerLinear, nullptr);

    // Pixel grid (only the visible part).
    if (showGrid_ && zoom_ >= 6.0f) {
        const ImU32 gridColor = IM_COL32(0, 0, 0, 40);
        const int x0 = std::max(0, int((origin.x - topLeft.x) / zoom_));
        const int x1 = std::min(s.width(), int((origin.x + size.x - topLeft.x) / zoom_) + 1);
        const int y0 = std::max(0, int((origin.y - topLeft.y) / zoom_));
        const int y1 = std::min(s.height(), int((origin.y + size.y - topLeft.y) / zoom_) + 1);
        for (int x = x0; x <= x1; ++x) {
            const float sx = topLeft.x + float(x) * zoom_;
            dl->AddLine(ImVec2(sx, std::max(topLeft.y, origin.y)), ImVec2(sx, std::min(bottomRight.y, origin.y + size.y)), gridColor);
        }
        for (int y = y0; y <= y1; ++y) {
            const float sy = topLeft.y + float(y) * zoom_;
            dl->AddLine(ImVec2(std::max(topLeft.x, origin.x), sy), ImVec2(std::min(bottomRight.x, origin.x + size.x), sy), gridColor);
        }
    }
    dl->AddRect(topLeft - ImVec2(1, 1), bottomRight + ImVec2(1, 1), IM_COL32(20, 20, 24, 255));

    auto boxRect = [&](const Box& b, ImU32 fill, ImU32 line, float thickness) {
        const ImVec2 a = topLeft + ImVec2(float(b.x), float(b.y)) * zoom_;
        const ImVec2 c = a + ImVec2(float(b.w), float(b.h)) * zoom_;
        dl->AddRectFilled(a, c, fill);
        dl->AddRect(a, c, line, 0, 0, thickness);
    };

    // Game data overlays.
    const bool boxTool = tool_ == Tool::Hitbox || tool_ == Tool::Hurtbox || tool_ == Tool::Pivot;
    if (showBoxes_ || boxTool) {
        const Frame& f = s.frame(frame_);
        for (const Box& b : f.hurtboxes) boxRect(b, kHurtboxFill, kHurtboxColor, 1.5f);
        for (const Box& b : f.hitboxes) boxRect(b, kHitboxFill, kHitboxColor, 1.5f);
        const Point pv = (stroking_ && tool_ == Tool::Pivot) ? pivotPreview_ : f.pivot;
        const ImVec2 pc = topLeft + ImVec2(float(pv.x) + 0.5f, float(pv.y) + 0.5f) * zoom_;
        const float r = std::max(6.0f, zoom_ * 0.75f);
        dl->AddLine(pc - ImVec2(r, 0), pc + ImVec2(r, 0), kPivotColor, 2.0f);
        dl->AddLine(pc - ImVec2(0, r), pc + ImVec2(0, r), kPivotColor, 2.0f);
        dl->AddCircle(pc, r * 0.5f, kPivotColor, 0, 1.5f);
    }
    if (stroking_ && (tool_ == Tool::Hitbox || tool_ == Tool::Hurtbox)) {
        const bool hit = tool_ == Tool::Hitbox;
        boxRect(boxPreview_, hit ? kHitboxFill : kHurtboxFill, hit ? kHitboxColor : kHurtboxColor, 2.0f);
        const std::string label = std::to_string(boxPreview_.w) + "x" + std::to_string(boxPreview_.h);
        dl->AddText(topLeft + ImVec2(float(boxPreview_.x), float(boxPreview_.y)) * zoom_ - ImVec2(0, ImGui::GetFontSize() + 2),
                    IM_COL32_WHITE, label.c_str());
    }

    // Brush cursor.
    if (hovered && !spaceHeld) {
        const int bs = (tool_ == Tool::Pencil || tool_ == Tool::Eraser || tool_ == Tool::Line || tool_ == Tool::Rect) ? brushSize_ : 1;
        const ImVec2 a = topLeft + ImVec2(float(px.x - (bs - 1) / 2), float(px.y - (bs - 1) / 2)) * zoom_;
        const ImVec2 b = a + ImVec2(float(bs), float(bs)) * zoom_;
        if (tool_ == Tool::Pencil && zoom_ >= 2)
            dl->AddRectFilled(a, b, toU32(withAlpha(primary_, std::uint8_t(alpha(primary_) / 2))));
        dl->AddRect(a - ImVec2(1, 1), b + ImVec2(1, 1), IM_COL32(0, 0, 0, 200));
        dl->AddRect(a, b, IM_COL32(255, 255, 255, 220));
    }

    // Small hint in the corner.
    const std::string info = std::string(toolInfo(tool_).name) + "  |  frame " + std::to_string(frame_ + 1) + "  |  " +
                             s.layer(layer_).name;
    dl->AddText(origin + ImVec2(8, 6), IM_COL32(220, 220, 230, 200), info.c_str());

    dl->PopClipRect();
    ImGui::End();
}

}  // namespace sm::app
