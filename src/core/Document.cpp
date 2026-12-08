#include "core/Document.h"

#include <filesystem>

namespace sm {

Document::Document(Sprite sprite) : sprite_(std::move(sprite)) {}

std::string Document::displayName() const {
    if (path_.empty()) return "Untitled";
    return std::filesystem::path(path_).filename().string();
}

void Document::beginCelEdit(int layer, int frame) {
    if (pendingCel_) endCelEdit("Edit");
    pendingCel_ = History::CelChange{layer, frame, sprite_.cel(layer, frame)};
}

bool Document::endCelEdit(const std::string& label) {
    if (!pendingCel_) return false;
    History::CelChange before = std::move(*pendingCel_);
    pendingCel_.reset();
    if (before.image == sprite_.cel(before.layer, before.frame)) return false;
    history_.push(label, std::move(before));
    markDirty();
    return true;
}

void Document::cancelCelEdit() {
    if (!pendingCel_) return;
    sprite_.cel(pendingCel_->layer, pendingCel_->frame) = std::move(pendingCel_->image);
    pendingCel_.reset();
    touch();
}

void Document::snapshot(const std::string& label) {
    if (pendingCel_) endCelEdit("Edit");
    history_.push(label, History::SpriteChange{sprite_});
}

bool Document::undo() {
    if (pendingCel_) endCelEdit("Edit");
    if (!history_.undo(sprite_)) return false;
    markDirty();
    return true;
}

bool Document::redo() {
    if (pendingCel_) endCelEdit("Edit");
    if (!history_.redo(sprite_)) return false;
    markDirty();
    return true;
}

}  // namespace sm
