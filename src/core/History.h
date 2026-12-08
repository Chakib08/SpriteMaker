#pragma once

#include "core/Sprite.h"

#include <cstddef>
#include <deque>
#include <string>
#include <variant>
#include <vector>

namespace sm {

// Undo/redo stack. Each entry holds the *other* state of whatever it changed;
// undo and redo just swap that state with the sprite's current one, so one
// entry type serves both directions.
//  - CelChange: a single cel's pixels (cheap; used for every brush stroke).
//  - SpriteChange: the whole sprite (used for structural edits: layers,
//    frames, boxes, palette, tags, canvas size). Sprites are small, so this
//    keeps every structural operation trivially correct.
class History {
public:
    struct CelChange {
        int layer = 0;
        int frame = 0;
        Image image;
    };
    struct SpriteChange {
        Sprite sprite;
    };
    using Change = std::variant<CelChange, SpriteChange>;

    struct Entry {
        std::string label;
        Change change;
    };

    explicit History(std::size_t limit = 200) : limit_(limit) {}

    // Records the state *before* an edit. Clears the redo stack.
    void push(std::string label, Change before);

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    const std::string& undoLabel() const;
    const std::string& redoLabel() const;

    bool undo(Sprite& sprite);
    bool redo(Sprite& sprite);
    void clear();

    std::size_t undoCount() const { return undo_.size(); }
    std::size_t redoCount() const { return redo_.size(); }

private:
    static void swapWith(Sprite& sprite, Change& change);

    std::size_t limit_;
    std::deque<Entry> undo_;
    std::vector<Entry> redo_;
};

}  // namespace sm
