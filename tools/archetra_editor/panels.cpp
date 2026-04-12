#include "panels.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <string>

namespace editor {
namespace ui = ImGui;
namespace {

constexpr ImVec4 accent{0.37f, 0.87f, 0.76f, 1};
constexpr ImVec4 muted{0.61f, 0.68f, 0.77f, 1};
constexpr ImVec4 amber{1, 0.68f, 0.35f, 1};
constexpr auto panel = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                       ImGuiWindowFlags_NoSavedSettings;

void literal(const std::string& text)
{
    ui::PushTextWrapPos(0);
    ui::TextUnformatted(text.data(), text.data() + text.size());
    ui::PopTextWrapPos();
}

void heading(const char* label)
{
    ui::TextColored(accent, "%s", label);
}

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

bool primary(const char* text)
{
    ui::PushStyleColor(ImGuiCol_Button, ImVec4{0.09f, 0.40f, 0.36f, 1});
    const bool clicked = ui::Button(text);
    ui::PopStyleColor();
    return clicked;
}

bool object_row(const scene::Object& object, bool selected, int depth)
{
    const auto id = std::to_string(object.id.value);
    ui::PushID(id.c_str());
    const float indent = float(std::min(depth, 6)) * 13;
    const auto origin = ui::GetCursorScreenPos();
    const float right = origin.x + ui::GetContentRegionAvail().x;
    const bool clicked = ui::Selectable("##row", selected, 0, {0, 21});
    const auto label = "#" + id;
    const float id_x = right - ui::CalcTextSize(label.c_str()).x;
    auto* draw = ui::GetWindowDrawList();
    const float left = origin.x + indent + 16;
    const auto color = object.mesh ? accent : muted;
    draw->AddCircleFilled({left - 9, origin.y + 10}, 3, ui::GetColorU32(color));
    if (id_x > left + 5) {
        draw->PushClipRect({left, origin.y}, {id_x - 5, origin.y + 21}, true);
        draw->AddText({left, origin.y + 2}, ui::GetColorU32(ImGuiCol_Text), object.name.c_str());
        draw->PopClipRect();
    }
    draw->AddText({id_x, origin.y + 2}, ui::GetColorU32(muted), label.c_str());
    if (ui::IsItemHovered()) {
        ui::BeginTooltip();
        ui::PushTextWrapPos(360);
        ui::TextUnformatted(object.name.c_str());
        ui::PopTextWrapPos();
        ui::TextUnformatted(label.c_str());
        ui::EndTooltip();
    }
    ui::PopID();
    return clicked;
}

void inspector(Editor& editor, Layout& layout)
{
    heading("HIERARCHY");
    ui::SameLine();
    ui::TextDisabled("%zu", editor.document.objects().size());
    if (primary("+ Root"))
        editor.begin(Edit::root);
    ui::SameLine();
    ui::BeginDisabled(!editor.selection);
    if (ui::Button("+ Child"))
        editor.begin(Edit::child);
    ui::SameLine();
    if (ui::Button("Delete"))
        editor.begin(Edit::erase);
    ui::EndDisabled();

    if (editor.reset_sidebar)
        ui::SetNextWindowScroll({0, 0});
    if (ui::BeginChild("Objects", {0, 188}, ImGuiChildFlags_Borders)) {
        ui::PushID(editor.generation);
        const auto rows = hierarchy(editor.document);
        if (rows.empty())
            ui::TextDisabled("No objects");
        ImGuiListClipper clipper;
        clipper.Begin(int(rows.size()));
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const auto& object = editor.document.objects()[rows[i].index];
                if (object_row(object, object.id == editor.selection, rows[i].depth) &&
                    editor.draft.edit == Edit::none)
                    editor.selection = object.id;
            }
        }
        ui::PopID();
    }
    ui::EndChild();
    ui::Spacing();
    heading("INSPECTOR");
    const auto* selected = editor.selection ? editor.document.find(*editor.selection) : nullptr;
    if (!selected) {
        ui::TextDisabled("Select an object in the hierarchy.");
        return;
    }
    const auto& obj = *selected;
    const auto id = std::to_string(obj.id.value);
    ui::PushID(editor.generation);
    ui::PushID(id.c_str());
    literal(obj.name);
    ui::TextDisabled("ID %s", id.c_str());
    if (ui::Button("Rename"))
        editor.begin(Edit::rename);
    ui::SameLine();
    if (ui::Button("Reparent"))
        editor.begin(Edit::parent);
    ui::SameLine();
    if (ui::Button("Focus"))
        layout.focus = true;
    if (obj.parent)
        ui::Text("Parent   #%s", std::to_string(obj.parent->value).c_str());
    else
        ui::TextDisabled("Parent   Scene root");
    if (ui::Button("Edit mesh"))
        editor.begin(Edit::mesh);
    ui::SameLine();
    literal(obj.mesh.value_or("No mesh"));
    ui::Separator();
    heading("LOCAL TRANSFORM");
    const char* labels[] = {"Origin", "X axis", "Y axis", "Z axis"};
    for (int i = 0; i < 4; ++i) {
        const int col = (i + 3) % 4;
        ui::TextColored(muted, "%s", labels[i]);
        ui::SameLine(85);
        ui::Text("%.5g   %.5g   %.5g", obj.local(0,col), obj.local(1,col), obj.local(2,col));
        if (ui::IsItemHovered())
            ui::SetTooltip("%.9g   %.9g   %.9g", obj.local(0,col), obj.local(1,col), obj.local(2,col));
    }
    if (primary("Edit transform"))
        editor.begin(Edit::transform);
    ui::PopID();
    ui::PopID();
}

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
    ui::SetNextWindowSize({std::min(size.x, 462.0f), 0});
    ui::SetNextWindowSizeConstraints({0,0}, size);
    if (!ui::BeginPopupModal(name, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
        return;
    // Keep the Parents child window stable. Scope its rows inside BeginChild.
    ui::PushID(edit == Edit::parent ? 0 : editor.generation);
    inputs(editor);
    if (!editor.error.empty()) {
        ui::PushStyleColor(ImGuiCol_Text, amber);
        literal(std::string(name) + " failed. " + editor.error);
        ui::PopStyleColor();
    }
    ui::Separator();
    const char* ok = editor.draft.confirm ? (edit == Edit::save_as ? "Replace" : "Discard") : "Apply";
    const bool apply = primary(ok);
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

} // namespace

Layout panels(Editor& editor)
{
    const auto size = ui::GetIO().DisplaySize;
    Layout layout{std::max(0.f, size.x - 366), std::min(54.f, size.y)};
    ui::SetNextWindowPos({0, 0});
    ui::SetNextWindowSize({size.x, layout.top});
    ui::Begin("Files", nullptr, panel);
    if (size.x >= 500) {
        logo_icon(24, layout.top / 2, 10.5f, ui::GetColorU32(ImGuiCol_Text));
        ui::SetCursorPosX(44);
        ui::AlignTextToFramePadding();
        heading("ARCHETRA");
        ui::SameLine(134);
    }
    if (ui::Button("Open"))
        editor.begin(Edit::open);
    ui::SameLine();
    if (primary("Save"))
        editor.begin(Edit::save);
    ui::SameLine();
    if (ui::Button("Save As"))
        editor.begin(Edit::save_as);
    if (layout.right > 0) {
        ui::SameLine();
        if (ui::Button("Reset view"))
            layout.reset = true;
    }
    ui::SameLine();
    const auto label = editor.path.empty() ? std::string("Untitled") : utf8(editor.path.filename());
    ui::TextColored(editor.dirty ? amber : muted, "%s%s", editor.dirty ? "* " : "", label.c_str());
    if (ui::IsItemHovered() && !editor.path.empty())
        ui::SetTooltip("%s", utf8(editor.path).c_str());
    ui::End();
    if (size.y > layout.top) {
        ui::SetNextWindowPos({layout.right, layout.top});
        ui::SetNextWindowSize({size.x - layout.right, size.y - layout.top});
        if (editor.reset_sidebar)
            ui::SetNextWindowScroll({0, 0});
        ui::Begin("Scene", nullptr, panel & ~ImGuiWindowFlags_NoScrollbar);
        inspector(editor, layout);
        ui::End();
        editor.reset_sidebar = false;
    }
    dialog(editor);
    return layout;
}

void viewport_labels(Layout layout, const std::string& warning, bool empty)
{
    const float height = ui::GetIO().DisplaySize.y;
    if (layout.right <= 0 || layout.top >= height)
        return;
    auto* draw = ui::GetBackgroundDrawList();
    draw->PushClipRect({0, layout.top}, {layout.right, height});
    const auto subdued = ui::GetColorU32(muted);
    draw->AddText({18, layout.top + 16}, subdued, "PERSPECTIVE");
    draw->AddText({18, height - 33}, subdued, "Drag  Orbit     Wheel  Zoom     F  Focus     R  Reset");
    if (empty) {
        const ImVec2 c{layout.right / 2, (height + layout.top) / 2 - 34};
        const auto ink = ui::GetColorU32(accent);
        ImVec2 outline[] = {{c.x,c.y-34}, {c.x+33,c.y-17}, {c.x+33,c.y+18},
                            {c.x,c.y+35}, {c.x-33,c.y+18}, {c.x-33,c.y-17}};
        draw->AddPolyline(outline, 6, ink, ImDrawFlags_Closed, 2);
        draw->AddLine(outline[1], c, ink, 2);
        draw->AddLine(outline[5], c, ink, 2);
        draw->AddLine(outline[3], c, ink, 2);
        const char* tip = "Create a root object to begin";
        draw->AddText({c.x - ui::CalcTextSize(tip).x / 2, c.y + 54}, subdued, tip);
    }
    if (!warning.empty())
        draw->AddText({18, layout.top + 42}, ui::GetColorU32(amber), warning.c_str());
    draw->PopClipRect();
}

} // namespace editor
