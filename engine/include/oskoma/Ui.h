#pragma once
#include "oskoma/GameObject.h"

namespace oskoma {

struct UiRect {
    glm::vec2 min, size;   // pixels, origin top-left, +y down
    bool Contains(glm::vec2 p) const {
        return p.x >= min.x && p.y >= min.y && p.x < min.x + size.x && p.y < min.y + size.y;
    }
};

// Anchor 0..8 = top-left, top, top-right, left, center, ... bottom-right.
inline glm::vec2 AnchorFraction(int anchor) { return {(anchor % 3) * 0.5f, (anchor / 3) * 0.5f}; }

// The element's anchor point sits on the same point of the screen, moved by
// transform.position (pixels). transform.scale is its size.
inline UiRect Layout(const GameObject& object, glm::vec2 screen) {
    const glm::vec2 size = glm::max(glm::vec2(object.transform.scale), glm::vec2(1.0f));
    const glm::vec2 anchor = AnchorFraction(object.anchor);
    return {anchor * (screen - size) + glm::vec2(object.transform.position), size};
}

} // namespace oskoma
