#pragma once

#include "editing.hpp"
#include "workspace.hpp"

#include <imgui.h>

#include <set>
#include <span>

namespace editor {

struct Typeface {
    ImFont* regular{};
    ImFont* strong{};
};

struct Appearance {
    Typeface segoe, yahei;
    bool chinese{}, dark{}, builtin{};
    int size = 20;

    void load_fonts();
    void apply() const;
    Typeface face() const { return chinese ? yahei : segoe; }
};

struct Workspace {
    Appearance appearance;
    Columns columns;
    bool grid = true;
    bool statistics = true, objects = true;
    bool object = true, local = true, world{}, mesh = true;
    std::set<ObjectId> collapsed;
    bool reset_tree{}, reset_inspector{};
    std::optional<Panel> pressed;
    bool dragging{};
};

struct Actions {
    bool toggle_play{}, reset{}, focus{}, arranging{};
};

struct Navigation {
    int button = -1;
    std::array<bool, 6> held{};
    void update(Camera&, Rect, Workspace&, Actions&, bool playing);
};

void toolbar(Editor&, Workspace&, Actions&, bool playing, Rect);
void arrow(float x, float y, bool expanded);
void tree_panel(Editor&, Workspace&);
void properties(Editor&, Workspace&, Actions&, std::span<const math::Mat4>);
void dialog(Editor&);
void panels(Editor&, Workspace&, Layout&, Actions&, bool playing, bool focused,
            std::span<const math::Mat4> worlds);
void overlays(const Workspace&, const Layout&, const Camera&, bool playing, bool empty,
              const std::string& warning);

} // namespace editor
