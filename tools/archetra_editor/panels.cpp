#include "panels.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace editor {
namespace ui = ImGui;
namespace {

constexpr const char* titles[] = {"Hierarchy", "Scene", "Inspector"};

void logo_icon(float cx, float cy, float radius, ImU32 ink)
{
    auto* draw = ui::GetWindowDrawList();
    const float scale = radius / 163.75f;
    const float pad = 1.1f / scale;
    const auto pt = [&](float x, float y) -> ImVec2 {
        return {cx + (x - 152.25f) * scale, cy + (y - 164.75f) * scale};
    };
    const auto quad = [&](ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d) {
        const ImVec2 poly[] = {a, b, c, d};
        draw->AddConvexPolyFilled(poly, 4, ink);
    };

    const float y_seam = 98.5f + pad;
    const float dx_out = 0.382f * pad;
    quad(pt(125.0f, 1.0f), pt(180.0f, 1.0f), pt(217.4f + dx_out, y_seam), pt(87.6f - dx_out, y_seam));

    draw->PathLineTo(pt(87.6f, 98.5f));
    draw->PathLineTo(pt(143.6f, 98.5f));
    draw->PathLineTo(pt(123.5f, 149.5f));
    draw->PathBezierQuadraticCurveTo(pt(115.2f, 168.8f), pt(96.5f, 158.8f), 8);
    draw->PathLineTo(pt(70.2f, 143.0f));
    draw->PathFillConvex(ink);

    draw->PathLineTo(pt(161.5f, 98.5f));
    draw->PathLineTo(pt(217.4f, 98.5f));
    draw->PathLineTo(pt(233.7f, 141.8f));
    draw->PathLineTo(pt(201.5f, 159.5f));
    draw->PathBezierQuadraticCurveTo(pt(186.8f, 166.6f), pt(181.6f, 153.0f), 8);
    draw->PathFillConvex(ink);

    const float shelf_l = std::min(131.5f, 94.3f + pad);
    const float shelf_r = std::max(172.0f, 209.7f - pad);
    quad(pt(55.5f, 181.8f), pt(shelf_l, 237.5f), pt(61.3f, 328.5f), pt(0.0f, 328.5f));
    quad(pt(55.5f, 181.8f), pt(131.5f, 228.0f), pt(131.5f, 237.5f), pt(94.3f, 237.5f));
    quad(pt(248.3f, 180.0f), pt(304.5f, 328.5f), pt(243.0f, 328.5f), pt(shelf_r, 237.5f));
    quad(pt(248.3f, 180.0f), pt(209.7f, 237.5f), pt(172.0f, 237.5f), pt(172.0f, 228.0f));

    const float ideal = 2.1f * scale;
    const float width = std::max(1.0f, ideal);
    const unsigned base_a = (ink >> IM_COL32_A_SHIFT) & 0xFFu;
    const auto wire_a = static_cast<unsigned>(base_a * std::clamp(ideal / width, 0.28f, 1.0f));
    const ImU32 wire_ink = (ink & ~IM_COL32_A_MASK) | (wire_a << IM_COL32_A_SHIFT);
    draw->AddLine(pt(130.5f, 228.7f), pt(173.0f, 228.7f), wire_ink, width);
    draw->AddLine(pt(75.5f, 145.5f), pt(60.8f, 185.0f), wire_ink, width);
    draw->AddLine(pt(85.2f, 151.5f), pt(70.5f, 191.0f), wire_ink, width);
    draw->AddLine(pt(95.0f, 157.5f), pt(80.2f, 197.0f), wire_ink, width);
}

void begin_window(const char* name, Rect rect, ImVec2 padding, bool scroll = false)
{
    auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (scroll)
        flags &= ~ImGuiWindowFlags_NoScrollbar;
    ui::SetNextWindowPos({rect.left, rect.top});
    ui::SetNextWindowSize({rect.width(), rect.height()});
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
    ui::Begin(name, nullptr, flags);
    ui::PopStyleVar();
}

void fonts(Appearance& look)
{
    ui::TextDisabled("Typeface");
    if (look.segoe.regular && ui::Selectable(look.builtin ? "Default" : "Segoe UI", !look.chinese))
        look.chinese = false;
    if (look.yahei.regular && ui::Selectable("Microsoft YaHei", look.chinese))
        look.chinese = true;
    ui::Separator();
    ui::TextDisabled("Size");
    for (int size : {18, 20, 22, 24})
        if (ui::Selectable((std::to_string(size) + " px").c_str(), size == look.size))
            look.size = size;
}

void commands(Editor& e, Workspace& ws, Actions& actions, bool playing, bool compact)
{
    const auto command = [compact](const char* name, float width = 0) {
        if (compact)
            return ui::MenuItem(name);
        ui::SameLine();
        return ui::Button(name, {width, 0});
    };
    if (!playing) {
        const float width = std::max(72.f, ui::GetFontSize() * 3.5f);
        if (command("Open", width))
            e.begin(Edit::open);
        if (command("Save", width))
            e.begin(Edit::save);
        if (command("Save As", width + 16))
            e.begin(Edit::save_as);
    }
    actions.reset = command("Reset view");
    if (!playing && command("Reset layout")) {
        ws.columns = {};
        actions.arranging = true;
    }
}

void settings(Appearance& look, bool compact)
{
    if (compact) {
        if (ui::MenuItem(look.dark ? "Light" : "Dark"))
            look.dark = !look.dark;
        ui::Separator();
        fonts(look);
        return;
    }
    if (ui::Button(look.dark ? "Light" : "Dark", {74, 0}))
        look.dark = !look.dark;
    ui::SameLine();
    const auto label = (look.builtin ? "Aa " : "Aa    ") + std::to_string(look.size) + " px";
    if (ui::Button(label.c_str(), {126, 0}))
        ui::OpenPopup("Typography");
    ui::SetNextWindowPos({ui::GetItemRectMax().x, ui::GetItemRectMax().y + 5}, ImGuiCond_Always, {1, 0});
    if (ui::BeginPopup("Typography")) {
        fonts(look);
        ui::EndPopup();
    }
}

void title_drag(Workspace& ws, const Layout& layout, Actions& actions, bool enabled)
{
    const auto& io = ui::GetIO();
    const auto mouse = io.MousePos;
    actions.arranging |= ws.pressed.has_value();
    if (!enabled || ui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ws.pressed.reset();
        return;
    }
    if (!ws.pressed)
        return;
    const Panel source = *ws.pressed;
    ws.dragging |= io.MouseDragMaxDistanceSqr[0] >= 25;
    const auto destination = layout.hit(mouse.x, mouse.y);
    const bool exchange = ws.dragging && destination && *destination != source;
    if (ui::IsMouseReleased(0)) {
        if (exchange) {
            // A folded title shares the scene strip and may have passed its open neighbour.
            std::ranges::sort(ws.columns.order, {}, [&](Panel p) { return layout.titles[p].left; });
            ws.columns.swap(source, *destination);
        } else if (!ws.dragging && source != scene_panel && layout.titles[source].contains(mouse.x, mouse.y))
            ws.columns.open[source] = !ws.columns.open[source];
        ws.pressed.reset();
        return;
    }
    if (!ui::IsMouseDown(0)) {
        ws.pressed.reset();
        return;
    }
    if (!ws.dragging || !ui::IsMousePosValid())
        return;

    ui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    auto* draw = ui::GetForegroundDrawList();
    const auto edge = ui::GetColorU32(ImGuiCol_CheckMark);
    const auto label = titles[source];
    if (exchange) {
        for (auto rect : {layout.titles[*destination], layout.bodies[*destination]}) {
            if (rect.width() <= 2 || rect.height() <= 2)
                continue;
            const ImVec2 a{rect.left + 1, rect.top + 1}, b{rect.right - 1, rect.bottom - 1};
            draw->AddRectFilled(a, b, IM_COL32(59, 207, 227, 45));
            draw->AddRect(a, b, edge, 0, 0, 2);
        }
    }
    const auto size = ui::CalcTextSize(label);
    const float width = size.x + 24 + (exchange ? 40 + ui::CalcTextSize(titles[*destination]).x : 0);
    const float x = std::max(0.f, std::min(mouse.x + 14, io.DisplaySize.x - width - 6));
    const float y = std::max(0.f, std::min(mouse.y + 16, io.DisplaySize.y - size.y - 22));
    const ImVec2 end{x + width, y + size.y + 16};
    draw->AddRectFilled({x, y}, end, ui::GetColorU32(ImGuiCol_WindowBg));
    draw->AddRect({x, y}, end, edge);
    const auto ink = ui::GetColorU32(ImGuiCol_Text);
    draw->AddText({x + 12, y + 8}, ink, label);
    if (exchange) {
        const float mid = x + 32 + size.x;
        for (float direction : {-1.f, 1.f}) {
            const float line = y + 8 + size.y / 2 - 3 * direction;
            const ImVec2 tip{mid + 9 * direction, line};
            draw->AddLine({mid - 9 * direction, line}, tip, edge, 1.8f);
            draw->AddLine(tip, {mid + 4 * direction, line - 5 * direction}, edge, 1.8f);
        }
        draw->AddText({mid + 20, y + 8}, ink, titles[*destination]);
    }
}

void title_strip(Workspace& ws, const Layout& layout, bool playing, bool enabled)
{
    ui::PushStyleColor(ImGuiCol_WindowBg, ui::GetStyleColorVec4(ImGuiCol_TitleBg));
    for (Panel p : ws.columns.order) {
        const auto r = layout.titles[p];
        if (r.width() <= 0 || r.height() <= 0)
            continue;
        begin_window(titles[p], r, {0, 0});
        const bool grid = !playing && p == scene_panel && r.width() >= 200;
        const float grip = r.width() - (grid ? 100 : 0);
        const float y = (r.top + r.bottom) / 2;
        auto* draw = ui::GetWindowDrawList();
        if (!playing) {
            ui::InvisibleButton("Move", {grip, r.height()});
            if (enabled && ui::IsItemActivated()) {
                ws.pressed = p;
                ws.dragging = false;
            }
            if (enabled && (ui::IsItemHovered() || ws.pressed == p)) {
                ui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
                draw->AddRectFilled({r.left + 1, r.top + 1}, {r.left + grip - 1, r.bottom - 1},
                                    ui::GetColorU32(ws.pressed == p ? ImGuiCol_Header : ImGuiCol_HeaderHovered));
            }
            for (int row : {-1, 0, 1})
                for (float dx : {12.f, 17.f})
                    draw->AddCircleFilled({r.left + dx, y + row * 5.f}, 1.4f, ui::GetColorU32(ImGuiCol_TextDisabled));
            if (p != scene_panel)
                arrow(r.left + 35, y, ws.columns.open[p]);
        }
        const float offset = playing ? 12.f : p == scene_panel ? 29.f : 49.f;
        const char* label = playing ? "Playback" : titles[p];
        const float size = ui::GetFontSize();
        draw->AddText(ws.appearance.face().strong, size, {r.left + offset, r.top + 8},
                      ui::GetColorU32(ImGuiCol_Text), label,
                      r.width() < offset + 3 * size ? label + 1 : nullptr);
        if (p == scene_panel && r.width() > 340)
            draw->AddText({r.left + size * 5.5f, r.top + 8}, ui::GetColorU32(ImGuiCol_TextDisabled), "Perspective");
        if (grid) {
            ui::SetCursorPos({r.width() - 93, 3});
            ui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1);
            ui::Checkbox("Grid", &ws.grid);
            ui::PopStyleVar();
        }
        ui::End();
    }
    ui::PopStyleColor();
}

} // namespace

void toolbar(Editor& e, Workspace& ws, Actions& actions, bool playing, Rect rect)
{
    const auto size = ui::GetIO().DisplaySize;
    const float font = ui::GetFontSize();
    const float bar = rect.height();
    begin_window("Toolbar", rect, {12, 8});
    const bool compact = size.x < 42 * font;
    if (size.x >= 50 * font) {
        logo_icon(24, bar / 2, font * 0.56f, ui::GetColorU32(ImGuiCol_Text));
        ui::SetCursorPosX(44);
        ui::AlignTextToFramePadding();
        ui::PushFont(ws.appearance.face().strong, font);
        ui::TextUnformatted("Archetra");
        ui::PopFont();
        ui::SameLine(148);
    }
    ui::BeginDisabled(e.draft.edit != Edit::none || ws.pressed.has_value());
#ifdef ARCHETRA_EDITOR_PLAY
    actions.toggle_play = ui::Button(playing ? "Stop" : "Play", {72, 0});
#else
    ui::BeginDisabled();
    ui::Button("Play", {72, 0});
    ui::EndDisabled();
    if (ui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ui::SetTooltip("Enable ARCHETRA_BUILD_ECS to use Play.");
#endif
    const auto file = (e.dirty ? "* " : "") + (e.path.empty() ? std::string("Untitled") : utf8(e.path.filename()));
    if (compact) {
        ui::SameLine();
        if (ui::Button("Menu"))
            ui::OpenPopup("Commands");
        if (ui::BeginPopup("Commands")) {
            commands(e, ws, actions, playing, true);
            if (!playing)
                ui::MenuItem("Grid", nullptr, &ws.grid);
            ui::Separator();
            settings(ws.appearance, true);
            ui::EndPopup();
        }
    } else {
        commands(e, ws, actions, playing, false);
    }
    const float x = ui::GetItemRectMax().x + 20;
    const float end = size.x - (compact ? 10 : 226);
    if (end > x + 20) {
        ui::SameLine(x);
        ui::PushClipRect({x, 0}, {end, bar}, true);
        ui::TextDisabled("%s", file.c_str());
        ui::PopClipRect();
        if (ui::IsItemHovered())
            ui::SetTooltip("%s", utf8(e.path).c_str());
    }
    if (!compact) {
        ui::SameLine(size.x - 211);
        settings(ws.appearance, false);
    }
    ui::EndDisabled();
    ui::End();
}

void panels(Editor& e, Workspace& ws, Layout& layout, Actions& actions, bool playing,
            bool focused, std::span<const math::Mat4> worlds)
{
    const bool enabled = !playing && focused && e.draft.edit == Edit::none &&
                         !ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    title_drag(ws, layout, actions, enabled);
    const auto size = ui::GetIO().DisplaySize;
    if (actions.arranging)
        layout = ws.columns.arrange(size.x, size.y, ui::GetFontSize(), playing);
    title_strip(ws, layout, playing, enabled);
    actions.arranging |= ws.pressed.has_value();
    if (e.reset_sidebar) {
        ws.collapsed.clear();
        ws.reset_tree = ws.reset_inspector = true;
        e.reset_sidebar = false;
    }
    if (!playing) {
        for (Panel p : {hierarchy_panel, inspector_panel}) {
            const auto r = layout.bodies[p];
            if (r.width() <= 0 || r.height() <= 0)
                continue;
            bool& reset = p == hierarchy_panel ? ws.reset_tree : ws.reset_inspector;
            if (reset)
                ui::SetNextWindowScroll({0, 0});
            begin_window(p == hierarchy_panel ? "Object list" : "Properties", r, {10, 10}, true);
            reset = false;
            ui::PushID(e.generation);
            if (p == hierarchy_panel)
                tree_panel(e, ws);
            else
                properties(e, ws, actions, worlds);
            ui::PopID();
            ui::End();
        }
    }
    if (layout.footer.height() > 0) {
        begin_window("Shortcuts", layout.footer, {12, 6});
        ui::TextDisabled("WASD  Move      Q/E  Height      RMB  Look      Drag  Orbit      Wheel  Zoom      R  Reset");
        if (!playing && size.x > 46 * ui::GetFontSize()) {
            ui::SameLine(0, 22);
            ui::TextDisabled("F  Focus      G  Grid");
        }
        ui::End();
    }
}

} // namespace editor
