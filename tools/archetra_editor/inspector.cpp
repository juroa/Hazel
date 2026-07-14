#include "panels.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace editor {
namespace ui = ImGui;

void arrow(float x, float y, bool expanded)
{
    auto* draw = ui::GetWindowDrawList();
    const auto ink = ui::GetColorU32(ImGuiCol_Text);
    if (expanded)
        draw->AddTriangleFilled({x - 5, y - 3}, {x + 5, y - 3}, {x, y + 4}, ink);
    else
        draw->AddTriangleFilled({x - 3, y - 5}, {x + 4, y}, {x - 3, y + 5}, ink);
}

namespace {

void cube_icon(float x, float y, float radius)
{
    auto* draw = ui::GetWindowDrawList();
    const float half = radius * .5f;
    const ImVec2 outline[] = {{x, y - radius}, {x + radius, y - half}, {x + radius, y + half},
                              {x, y + radius}, {x - radius, y + half}, {x - radius, y - half}};
    const auto ink = ui::GetColorU32(ImGuiCol_CheckMark);
    draw->AddPolyline(outline, 6, ink, ImDrawFlags_Closed, 1.6f);
    for (int i : {1, 3, 5})
        draw->AddLine({x, y}, outline[i], ink, 1.4f);
}

void literal(const std::string& text)
{
    ui::PushTextWrapPos(0);
    ui::TextUnformatted(text.data(), text.data() + text.size());
    ui::PopTextWrapPos();
}

void heading(const char* label)
{
    ui::TextColored(ui::GetStyleColorVec4(ImGuiCol_CheckMark), "%s", label);
}

bool section(const char* name, bool& expanded, const Appearance& look)
{
    const auto p = ui::GetCursorScreenPos();
    const float h = ui::GetFrameHeight();
    if (ui::InvisibleButton(name, {std::max(1.f, ui::GetContentRegionAvail().x), h}))
        expanded = !expanded;
    auto* draw = ui::GetWindowDrawList();
    draw->AddRectFilled(p, ui::GetItemRectMax(), ui::GetColorU32(ui::IsItemHovered() ?
                        ImGuiCol_HeaderHovered : ImGuiCol_FrameBg));
    arrow(p.x + 13, p.y + h / 2, expanded);
    draw->AddText(look.face().strong, ui::GetFontSize(), {p.x + 26, p.y + 5},
                  ui::GetColorU32(ImGuiCol_Text), name);
    return expanded;
}

void property(const char* name, const std::string& value)
{
    ui::TextDisabled("%s", name);
    if (ui::GetWindowWidth() > 8 * ui::GetFontSize())
        ui::SameLine(std::max(22 + ui::CalcTextSize("Objects").x, ui::GetWindowWidth() / 3));
    literal(value);
}

bool third(const char* label, int index)
{
    if (ui::GetWindowWidth() < 12 * ui::GetFontSize())
        return ui::Button(label, {-1, 0});
    if (index)
        ui::SameLine();
    const float space = ui::GetContentRegionAvail().x - (2 - index) * ui::GetStyle().ItemSpacing.x;
    return ui::Button(label, {std::floor(space / (3 - index)), 0});
}

bool object_row(const scene::Object& object, bool selected, int depth, Workspace* branch = nullptr)
{
    const auto id = std::to_string(object.id.value);
    const auto number = "#" + id;
    const auto p = ui::GetCursorScreenPos();
    const float width = std::max(1.f, ui::GetContentRegionAvail().x);
    const float height = ui::GetFrameHeight();
    const float indent = std::clamp(width - 125, 0.f, 108.f);
    const float x = p.x + std::min(indent, 18.f * depth);
    const float y = p.y + height / 2;
    ui::PushID(id.c_str());
    bool clicked = ui::InvisibleButton("row", {width, height});
    const bool hot = ui::IsItemHovered();
    auto* draw = ui::GetWindowDrawList();
    if (selected || hot)
        draw->AddRectFilled({p.x - 4, p.y}, {p.x + width + 4, p.y + height},
                            ui::GetColorU32(selected ? ImGuiCol_Header : ImGuiCol_HeaderHovered));
    if (selected)
        draw->AddRectFilled({p.x - 4, p.y}, {p.x - 1, p.y + height}, ui::GetColorU32(ImGuiCol_CheckMark));
    if (depth) {
        const auto line = ui::GetColorU32(ImGuiCol_Separator);
        draw->AddLine({x - 9, p.y - 5}, {x - 9, y}, line);
        draw->AddLine({x - 9, y}, {x + (branch ? 1 : 16), y}, line);
    }
    if (branch) {
        if (clicked && ui::GetIO().MousePos.x >= x && ui::GetIO().MousePos.x < x + 21) {
            if (!branch->collapsed.erase(object.id))
                branch->collapsed.insert(object.id);
            clicked = false;
        }
        arrow(x + 9, y, !branch->collapsed.contains(object.id));
    }
    const auto muted = ui::GetColorU32(ImGuiCol_TextDisabled);
    if (object.mesh)
        cube_icon(x + 32, y, 7);
    else {
        draw->AddRect({x + 24, y - 4}, {x + 40, y + 6}, muted);
        draw->AddLine({x + 24, y - 6}, {x + 31, y - 6}, muted, 2);
    }
    const float right = p.x + width - ui::CalcTextSize(number.c_str()).x - 3;
    const float end = right > x + 80 ? right - 4 : p.x + width;
    if (end > x + 46) {
        draw->PushClipRect({x + 46, p.y}, {end, p.y + height}, true);
        draw->AddText({x + 46, p.y + 5}, ui::GetColorU32(ImGuiCol_Text), object.name.c_str());
        draw->PopClipRect();
    }
    if (right > x + 80)
        draw->AddText({right, p.y + 5}, muted, number.c_str());
    if (hot && ui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        ui::BeginTooltip();
        ui::PushTextWrapPos(360);
        ui::TextUnformatted(object.name.c_str());
        ui::TextUnformatted(number.c_str());
        ui::PopTextWrapPos();
        ui::EndTooltip();
    }
    ui::PopID();
    return clicked;
}

void matrix(const math::Mat4& m)
{
    constexpr const char* labels[] = {"Position", "X axis", "Y axis", "Z axis"};
    constexpr const char* axes[] = {"X", "Y", "Z"};
    constexpr ImU32 colors[] = {IM_COL32(221, 55, 75, 255), IM_COL32(0, 152, 94, 255),
                                IM_COL32(52, 111, 226, 255)};
    const float width = std::max(1.f, ui::GetContentRegionAvail().x);
    const float line = ui::GetFontSize() + 6;
    float label = std::floor(width * .29f);
    float widest = 0;
    char values[4][3][32];
    for (int i = 0; i < 4; ++i) {
        label = std::max(label, ui::CalcTextSize(labels[i]).x + 8);
        for (int a = 0; a < 3; ++a) {
            auto& text = values[i][a];
            std::snprintf(text, sizeof(text), "%.4g", m(a, (i + 3) % 4));
            widest = std::max(widest, ui::CalcTextSize(text).x);
        }
    }

    // Move labels above the values before resorting to one component per line.
    const float required = 3 * (widest + 7);
    if (label + required > width)
        label = 0;
    const bool vertical = required > width;
    const float axis = vertical ? ui::GetFontSize() : 0;
    const float cell = vertical ? width - axis : (width - label) / 3;
    auto* draw = ui::GetWindowDrawList();
    const auto muted = ui::GetColorU32(ImGuiCol_TextDisabled);
    const auto ink = ui::GetColorU32(ImGuiCol_Text);
    const auto show = [&](float x, float y, float space, const char* text, ImU32 color, bool center) {
        float size = ui::CalcTextSize(text).x;
        if (size > space) {
            text = "...";
            size = ui::CalcTextSize(text).x;
            if (size > space)
                return;
        }
        draw->AddText({center ? x + (space - size) / 2 : x, y}, color, text);
    };
    if (!vertical) {
        const auto p = ui::GetCursorScreenPos();
        ui::Dummy({width, ui::GetFontSize()});
        for (int a = 0; a < 3; ++a)
            show(p.x + label + a * cell, p.y, cell - 3, axes[a], colors[a], true);
    }
    for (int i = 0; i < 4; ++i) {
        const auto p = ui::GetCursorScreenPos();
        const float extra = label ? 0 : line;
        ui::Dummy({width, extra + (vertical ? 3 : 1) * line});
        if (ui::IsItemHovered()) {
            const int column = (i + 3) % 4;
            ui::SetTooltip(vertical ? "X  %.9g\nY  %.9g\nZ  %.9g" : "%.9g   %.9g   %.9g",
                           m(0, column), m(1, column), m(2, column));
        }
        show(p.x + 3, p.y + 3, (label ? label : width) - 6, labels[i], muted, false);
        for (int a = 0; a < 3; ++a) {
            const float x = p.x + label + (vertical ? axis : a * cell);
            const float y = p.y + extra + (vertical ? a * line : 0);
            if (vertical)
                show(p.x, y + 3, axis, axes[a], colors[a], true);
            if (cell > 3)
                draw->AddRectFilled({x, y}, {x + cell - 3, y + line}, ui::GetColorU32(ImGuiCol_FrameBg));
            show(x + 2, y + 3, cell - 7, values[i][a], ink, true);
        }
    }
}

} // namespace

void tree_panel(Editor& e, Workspace& ws)
{
    const auto objects = e.document.objects();
    if (section("Statistics", ws.statistics, ws.appearance)) {
        int roots = 0, meshes = 0;
        for (const auto& obj : objects) {
            roots += !obj.parent;
            meshes += obj.mesh.has_value();
        }
        property("Objects", std::to_string(objects.size()));
        property("Roots", std::to_string(roots));
        property("Meshes", std::to_string(meshes));
        ui::Spacing();
    }
    if (!section("Objects", ws.objects, ws.appearance))
        return;
    if (third("+ Root", 0))
        e.begin(Edit::root);
    ui::BeginDisabled(!e.selection);
    if (third("+ Child", 1))
        e.begin(Edit::child);
    if (third("Delete", 2))
        e.begin(Edit::erase);
    ui::EndDisabled();
    if (objects.empty()) {
        ui::TextDisabled("No objects");
        return;
    }

    // Skip entire folded subtrees before clipping the remaining equal-height rows.
    const auto rows = hierarchy(e.document);
    std::vector<std::size_t> visible;
    visible.reserve(rows.size());
    for (std::size_t i = 0; i < rows.size();) {
        const auto [index, depth] = rows[i];
        visible.push_back(i++);
        if (ws.collapsed.contains(objects[index].id))
            while (i < rows.size() && rows[i].depth > depth)
                ++i;
    }
    ImGuiListClipper clipper;
    clipper.Begin(int(visible.size()));
    while (clipper.Step()) {
        for (int n = clipper.DisplayStart; n < clipper.DisplayEnd; ++n) {
            const auto i = visible[n];
            const auto [index, depth] = rows[i];
            const auto& obj = objects[index];
            const bool parent = i + 1 < rows.size() && rows[i + 1].depth > depth;
            if (object_row(obj, obj.id == e.selection, depth, parent ? &ws : nullptr) && e.draft.edit == Edit::none)
                e.selection = obj.id;
        }
    }
}

void properties(Editor& e, Workspace& ws, Actions& actions, std::span<const math::Mat4> worlds)
{
    if (!e.selection) {
        ui::TextDisabled("Select an object");
        return;
    }
    const auto* obj = e.document.find(*e.selection);
    if (section("Object", ws.object, ws.appearance)) {
        property("Name", obj->name);
        property("ID", "#" + std::to_string(obj->id.value));
        property("Parent", obj->parent ? e.document.find(*obj->parent)->name : "Scene root");
        if (third("Rename", 0))
            e.begin(Edit::rename);
        if (third("Reparent", 1))
            e.begin(Edit::parent);
        actions.focus = third("Focus", 2);
        ui::Spacing();
    }
    if (section("Local transform", ws.local, ws.appearance)) {
        matrix(obj->local);
        if (ui::Button("Edit transform", {-1, 0}))
            e.begin(Edit::transform);
        ui::Spacing();
    }
    if (section("World transform", ws.world, ws.appearance)) {
        matrix(worlds[obj - e.document.objects().data()]);
        ui::Spacing();
    }
    if (section("Mesh", ws.mesh, ws.appearance)) {
        property("Key", obj->mesh.value_or("None"));
        if (ui::Button("Edit mesh", {-1, 0}))
            e.begin(Edit::mesh);
    }
}

namespace {

void fields(const char* label, Transform::Fields& values)
{
    ui::PushID(label);
    ui::TextWrapped("%s", label);
    const float width = (ui::GetContentRegionAvail().x - 2 * ui::GetStyle().ItemSpacing.x) / 3;
    for (int i = 0; i < 3; ++i) {
        if (i)
            ui::SameLine();
        ui::PushID(i);
        ui::SetNextItemWidth(width);
        ui::InputText("##value", &values[i], ImGuiInputTextFlags_AutoSelectAll);
        ui::PopID();
    }
    ui::PopID();
}

const char* title(Edit edit)
{
    switch (edit) {
    case Edit::root: return "Create root";
    case Edit::child: return "Create child";
    case Edit::rename: return "Rename object";
    case Edit::mesh: return "Edit mesh";
    case Edit::transform: return "Edit transform";
    case Edit::parent: return "Reparent object";
    case Edit::erase: return "Delete leaf";
    case Edit::open: return "Open scene";
    case Edit::save: return "Save scene";
    case Edit::save_as: return "Save scene as";
    case Edit::close: return "Close editor";
    default: return "";
    }
}

void inputs(Editor& editor)
{
    auto& d = editor.draft;
    if (d.confirm) {
        if (d.edit == Edit::save_as)
            ui::TextWrapped("Replace the existing file?");
        else
            ui::TextWrapped("Discard unsaved changes? Cancel to return and save first.");
        literal(d.text);
    } else if (d.edit == Edit::transform) {
        const float step = (ui::GetContentRegionAvail().x + ui::GetStyle().ItemSpacing.x) / 3;
        const float start = ui::GetCursorPosX();
        heading("X");
        ui::SameLine(start + step);
        heading("Y");
        ui::SameLine(start + step * 2);
        heading("Z");
        fields("Translation in parent space", d.transform.position);
        fields("Parent rotation delta (degrees, X / Y / Z order)", d.transform.degrees);
        fields("Local column factors  (before rotation)", d.transform.factors);
        ui::Checkbox("Start from identity basis", &d.transform.reset_basis);
    } else if (d.edit == Edit::parent) {
        ui::TextUnformatted("New parent");
        if (editor.reset_parents)
            ui::SetNextWindowScroll({0, 0});
        if (ui::BeginChild("Parents", {0, 175}, ImGuiChildFlags_Borders)) {
            ui::PushID(editor.generation);
            if (ui::Selectable("Scene root", !d.parent))
                d.parent.reset();
            const auto objects = editor.document.objects();
            ImGuiListClipper list;
            list.Begin(int(objects.size()));
            while (list.Step())
                for (int i = list.DisplayStart; i < list.DisplayEnd; ++i)
                    if (object_row(objects[i], d.parent == objects[i].id, 0))
                        d.parent = objects[i].id;
            ui::PopID();
        }
        ui::EndChild();
        editor.reset_parents = false;
        if (ui::RadioButton("Keep Local", !d.keep_world))
            d.keep_world = false;
        ui::SameLine();
        if (ui::RadioButton("Keep World", d.keep_world))
            d.keep_world = true;
    } else if (d.edit == Edit::erase) {
        ui::TextWrapped("Delete this object? Only leaves can be removed.");
        literal(editor.document.find(*editor.selection)->name);
    } else if (d.edit == Edit::save) {
        literal(d.text);
    } else {
        const bool file = d.edit == Edit::open || d.edit == Edit::save_as;
        ui::TextUnformatted(file ? "File path (UTF-8)" : d.edit == Edit::mesh ? "Mesh key" : "Name");
        if (ui::IsWindowAppearing())
            ui::SetKeyboardFocusHere();
        ui::SetNextItemWidth(-1);
        ui::InputText("##text", &d.text, ImGuiInputTextFlags_AutoSelectAll);
        if (d.edit == Edit::root || d.edit == Edit::child)
            ui::Checkbox("Add cube mesh", &d.cube);
        if (d.edit == Edit::mesh) {
            if (ui::Button("Use cube"))
                d.text = "cube";
            ui::SameLine();
            if (ui::Button("Clear mesh"))
                d.text.clear();
        }
    }
}

} // namespace

void dialog(Editor& editor)
{
    const auto edit = editor.draft.edit;
    if (edit == Edit::none)
        return;
    if (edit == Edit::save && editor.error.empty() && editor.apply())
        return;

    const auto name = title(edit);
    if (!ui::IsPopupOpen(name)) {
        ui::OpenPopup(name);
        ui::SetNextWindowScroll({0, 0});
    }
    const auto size = ui::GetIO().DisplaySize;
    ui::SetNextWindowPos({size.x / 2, size.y / 2}, ImGuiCond_Always, {0.5f, 0.5f});
    ui::SetNextWindowSize({std::min(size.x, 560.0f), 0});
    ui::SetNextWindowSizeConstraints({0,0}, size);
    if (!ui::BeginPopupModal(name, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
        return;
    // Keep the Parents child window stable. Scope its rows inside BeginChild.
    ui::PushID(edit == Edit::parent ? 0 : editor.generation);
    inputs(editor);
    if (!editor.error.empty()) {
        ui::PushStyleColor(ImGuiCol_Text, ImVec4{0.92f, 0.32f, 0.23f, 1});
        literal(std::string(name) + " failed. " + editor.error);
        ui::PopStyleColor();
    }
    ui::Separator();
    const char* ok = editor.draft.confirm ? (edit == Edit::save_as ? "Replace" : "Discard") : "Apply";
    const bool apply = ui::Button(ok);
    ui::SameLine();
    const bool cancel = ui::Button("Cancel") || ui::IsKeyPressed(ImGuiKey_Escape, false);
    ui::PopID();
    if (cancel) {
        editor.cancel();
        ui::CloseCurrentPopup();
    } else if (apply && editor.apply()) {
        ui::CloseCurrentPopup();
    }
    ui::EndPopup();
}

} // namespace editor
