#pragma once

#include "../scene_view.hpp"

#include <array>
#include <optional>

namespace editor {

struct Rect {
    float left{}, top{}, right{}, bottom{};
    float width() const { return right - left; }
    float height() const { return bottom - top; }
    bool contains(float x, float y) const;
};

struct Pixels {
    int x, y, width, height;
    explicit operator bool() const { return width > 0 && height > 0; }
};

Pixels viewport_pixels(Rect scene, float width, float height, int fb_width, int fb_height);

enum Panel { hierarchy_panel, scene_panel, inspector_panel };

struct Layout {
    Rect toolbar, footer;
    std::array<Rect, 3> titles{}, bodies{};
    std::optional<Panel> hit(float x, float y) const;
};

struct Columns {
    std::array<Panel, 3> order{hierarchy_panel, scene_panel, inspector_panel};
    std::array<bool, 3> open{true, true, true};

    Layout arrange(float width, float height, float font, bool playing) const;
    void swap(Panel source, Panel destination);
};

struct Camera : scene_view::Camera {
    archetra::math::Vec3 forward() const;
    void turn(float dx, float dy, bool fixed_eye);
    void move(float forward_steps, float strafe, float up, bool fast, float seconds);
};

} // namespace editor
