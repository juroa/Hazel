#pragma once

#include "editing.hpp"

namespace editor {

struct Layout {
    float right, top; // Logical edges of the lower-left scene.
    bool focus{}, reset{};
};

Layout panels(Editor&);
void viewport_labels(Layout, const std::string& warning, bool empty);

} // namespace editor
