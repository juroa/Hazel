#include "panels.hpp"

#include <algorithm>
#include <cmath>

namespace editor {
namespace ui = ImGui;

void Navigation::update(Camera& camera, Rect scene, Workspace& ws, Actions& actions, bool playing)
{
    const auto& io = ui::GetIO();
    const bool inside = scene.contains(io.MousePos.x, io.MousePos.y) && !io.WantCaptureMouse;
    const bool keyboard = inside && !io.WantCaptureKeyboard && !io.WantTextInput &&
                          !io.KeyCtrl && !io.KeyAlt && !io.KeySuper;
    if (keyboard && ui::IsKeyPressed(ImGuiKey_R, false)) {
        camera = {};
        *this = {};
        return;
    }
    if (!inside) {
        *this = {};
        return;
    }
    if (keyboard && !playing) {
        actions.focus |= ui::IsKeyPressed(ImGuiKey_F, false);
        if (ui::IsKeyPressed(ImGuiKey_G, false))
            ws.grid = !ws.grid;
    }

    if (button >= 0 && !io.MouseDown[button])
        button = -1;
    if (button < 0) {
        if (ui::IsMouseClicked(0))
            button = 0;
        else if (ui::IsMouseClicked(1))
            button = 1;
    } else {
        camera.turn(io.MouseDelta.x, io.MouseDelta.y, button == 1);
    }
    camera.distance = std::clamp(camera.distance * std::exp(-io.MouseWheel * 0.13f), 0.3f, 500.f);

    // Only a fresh press in this viewport can start motion after capture or a mode change.
    constexpr ImGuiKey keys[]{ImGuiKey_W, ImGuiKey_S, ImGuiKey_D, ImGuiKey_A, ImGuiKey_E, ImGuiKey_Q};
    for (std::size_t i = 0; i < held.size(); ++i)
        held[i] = keyboard && ui::IsKeyDown(keys[i]) && (held[i] || ui::IsKeyPressed(keys[i], false));
    camera.move(float(held[0] - held[1]), float(held[2] - held[3]), float(held[4] - held[5]),
                io.KeyShift, io.DeltaTime);
}

namespace {

void compass(ImDrawList& draw, Rect scene, const Camera& camera, ImFont* font)
{
    const ImVec2 center{scene.right - 66, scene.top + 66};
    const ImVec2 a{center.x - 54, center.y - 54}, b{center.x + 54, center.y + 54};
    draw.AddRectFilled(a, b, ui::GetColorU32(ImGuiCol_WindowBg, .76f));
    draw.AddRect(a, b, ui::GetColorU32(ImGuiCol_Border));
    const float sy = std::sin(camera.yaw), cy = std::cos(camera.yaw);
    const float sp = std::sin(camera.pitch), cp = std::cos(camera.pitch);
    // Dot each world axis with camera right, screen down and camera back.
    struct Axis { float x, y, z; ImU32 color; const char* label; };
    std::array<Axis, 3> axes{{
        {cy, sy * sp, sy * cp, IM_COL32(217, 56, 76, 255), "X"},
        {0, -cp, sp, IM_COL32(0, 143, 94, 255), "Y"},
        {-sy, cy * sp, cy * cp, IM_COL32(43, 108, 221, 255), "Z"}
    }};
    std::ranges::sort(axes, {}, &Axis::z);
    for (const auto& axis : axes) {
        const ImVec2 tip{center.x - 37 * axis.x, center.y - 37 * axis.y};
        draw.AddLine(center, tip, ui::GetColorU32(axis.color, .35f), 2);
        draw.AddCircleFilled(tip, 4, IM_COL32_WHITE);
        draw.AddCircle(tip, 4, axis.color, 16, 1.6f);
    }
    for (const auto& axis : axes) {
        const ImVec2 tip{center.x + 37 * axis.x, center.y + 37 * axis.y};
        draw.AddLine(center, tip, axis.color, 2.6f);
        draw.AddCircleFilled(tip, 11.5f, axis.color, 32);
        const auto dim = font->CalcTextSizeA(18, 100, 0, axis.label);
        draw.AddText(font, 18, {tip.x - dim.x / 2, tip.y - dim.y / 2}, IM_COL32_WHITE, axis.label);
    }
}

} // namespace

void overlays(const Workspace& ws, const Layout& layout, const Camera& camera, bool playing,
              bool empty, const std::string& warning)
{
    const auto scene = layout.bodies[scene_panel];
    auto& draw = *ui::GetBackgroundDrawList();
    draw.PushClipRect({scene.left, scene.top}, {scene.right, scene.bottom});
    if (!playing && scene.width() >= 220 && scene.height() >= 245)
        compass(draw, scene, camera, ws.appearance.face().strong);
    if (empty) {
        const auto* hint = playing ? "No cubes to draw" : "Create a root object to begin";
        const auto size = ui::CalcTextSize(hint);
        if (scene.width() > size.x + 24) {
            const float x = scene.left + (scene.width() - size.x) / 2;
            const float y = scene.top + (scene.height() - size.y) / 2;
            draw.AddRectFilled({x - 10, y - 6}, {x + size.x + 10, y + size.y + 6},
                               ui::GetColorU32(ImGuiCol_WindowBg, .9f));
            draw.AddText({x, y}, ui::GetColorU32(ImGuiCol_Text), hint);
        }
    }
    draw.PopClipRect();
    if (!warning.empty()) {
        const float width = ui::GetIO().DisplaySize.x;
        auto& top = *ui::GetForegroundDrawList();
        const float y = layout.footer.top;
        top.AddRectFilled({0, y}, {width, layout.footer.bottom}, ui::GetColorU32(ImGuiCol_WindowBg));
        top.AddText({10, y + 5}, ws.appearance.dark ? IM_COL32(255, 172, 123, 255) :
                     IM_COL32(172, 56, 21, 255), warning.c_str());
        if (layout.footer.contains(ui::GetIO().MousePos.x, ui::GetIO().MousePos.y))
            ui::SetTooltip("%s", warning.c_str());
    }
}

} // namespace editor
