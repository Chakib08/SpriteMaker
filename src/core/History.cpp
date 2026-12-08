#include "core/History.h"

#include <utility>

namespace sm {

namespace {
const std::string kEmpty;
}

void History::push(std::string label, Change before) {
    undo_.push_back(Entry{std::move(label), std::move(before)});
    while (undo_.size() > limit_) undo_.pop_front();
    redo_.clear();
}

const std::string& History::undoLabel() const { return undo_.empty() ? kEmpty : undo_.back().label; }
const std::string& History::redoLabel() const { return redo_.empty() ? kEmpty : redo_.back().label; }

void History::swapWith(Sprite& sprite, Change& change) {
    if (auto* cel = std::get_if<CelChange>(&change)) {
        std::swap(sprite.cel(cel->layer, cel->frame), cel->image);
    } else {
        std::swap(sprite, std::get<SpriteChange>(change).sprite);
    }
}

bool History::undo(Sprite& sprite) {
    if (undo_.empty()) return false;
    Entry e = std::move(undo_.back());
    undo_.pop_back();
    swapWith(sprite, e.change);
    redo_.push_back(std::move(e));
    return true;
}

bool History::redo(Sprite& sprite) {
    if (redo_.empty()) return false;
    Entry e = std::move(redo_.back());
    redo_.pop_back();
    swapWith(sprite, e.change);
    undo_.push_back(std::move(e));
    return true;
}

void History::clear() {
    undo_.clear();
    redo_.clear();
}

}  // namespace sm
