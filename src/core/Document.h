#pragma once

#include "core/History.h"
#include "core/Sprite.h"

#include <cstdint>
#include <optional>
#include <string>

namespace sm {

// A sprite being edited: content + undo history + file path + dirty flag.
//
// Editing protocol:
//  - Pixel strokes: beginCelEdit() -> mutate sprite().cel(...) freely, calling
//    touch() after each change -> endCelEdit("label"). One undo step per stroke.
//  - Anything else: snapshot("label") *before* mutating sprite(), then markDirty().
class Document {
public:
    explicit Document(Sprite sprite);

    Sprite& sprite() { return sprite_; }
    const Sprite& sprite() const { return sprite_; }
    History& history() { return history_; }
    const History& history() const { return history_; }

    const std::string& path() const { return path_; }
    void setPath(std::string path) { path_ = std::move(path); }
    std::string displayName() const;

    bool dirty() const { return dirty_; }
    void markDirty() { dirty_ = true; touch(); }
    void markClean() { dirty_ = false; }

    // Bumped on every visible change; lets the UI know when to re-upload textures.
    std::uint64_t revision() const { return revision_; }
    void touch() { ++revision_; }

    void beginCelEdit(int layer, int frame);
    // Pushes an undo entry if the cel actually changed. Returns true if it did.
    bool endCelEdit(const std::string& label);
    // Restores the cel to its state at beginCelEdit() (used to cancel a stroke).
    void cancelCelEdit();
    bool celEditActive() const { return pendingCel_.has_value(); }
    // The cel as it was when the stroke began (for shape-tool previews).
    const Image* celEditBase() const { return pendingCel_ ? &pendingCel_->image : nullptr; }

    void snapshot(const std::string& label);

    bool undo();
    bool redo();

private:
    Sprite sprite_;
    History history_;
    std::string path_;
    bool dirty_ = false;
    std::uint64_t revision_ = 1;
    std::optional<History::CelChange> pendingCel_;
};

}  // namespace sm
