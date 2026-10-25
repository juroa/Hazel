#include "workspace.hpp"
#include "editing.hpp"

#include <algorithm>
#include <cmath>

namespace editor {

bool Rect::contains(float x, float y) const
{
    return x >= left && x < right && y >= top && y < bottom;
}

Pixels viewport_pixels(Rect scene, float width, float height, int fb_width, int fb_height)
{
    const int left = pixel_edge(scene.left, width, fb_width);
    const int right = pixel_edge(scene.right, width, fb_width);
    const int top = pixel_edge(scene.top, height, fb_height);
    const int bottom = pixel_edge(scene.bottom, height, fb_height);
    return {left, fb_height - bottom, right - left, bottom - top};
}

std::optional<Panel> Layout::hit(float x, float y) const
{
    for (Panel p : {hierarchy_panel, scene_panel, inspector_panel})
        if (titles[p].contains(x, y) || bodies[p].contains(x, y))
            return p;
    return {};
}

Layout Columns::arrange(float width, float height, float font, bool playing) const
{
    const float bar = std::min(height, font + 26);
    const float top = std::min(height, bar + font + 16);
    const float bottom = std::max(top, height - font - 12);
    Layout layout;
    layout.toolbar = {0, 0, width, bar};
    layout.footer = {0, bottom, width, height};
    if (playing) {
        layout.titles[scene_panel] = {0, bar, width, top};
        layout.bodies[scene_panel] = {0, top, width, bottom};
        return layout;
    }

    const float extra = std::max(0.f, font - 20);
    const bool compact = width < 870 + 25 * extra;
    const float tree = std::min(258 + 10 * extra, std::floor(width * (compact ? .40f : .32f)));
    const float properties = std::min(328 + 13 * extra, std::floor(width * (compact ? .42f : .38f)));
    const float titles[] = {tree, width - tree - properties, properties};
    const float left = open[hierarchy_panel] ? tree : 0;
    const float right = open[inspector_panel] ? properties : 0;
    const float bodies[] = {left, width - left - right, right};
    float x = 0;
    for (auto p : order) {
        layout.bodies[p] = {x, top, x + bodies[p], bottom};
        x += bodies[p];
    }
    // Keep open titles above their bodies. Folded titles share the enlarged scene strip.
    float next = layout.bodies[scene_panel].left;
    for (auto p : order) {
        const bool shared = p == scene_panel || !open[p];
        const float start = shared ? next : layout.bodies[p].left;
        layout.titles[p] = {start, bar, start + titles[p], top};
        if (shared)
            next += titles[p];
    }
    return layout;
}

void Columns::swap(Panel source, Panel destination)
{
    std::iter_swap(std::ranges::find(order, source), std::ranges::find(order, destination));
    open[source] = open[destination] = true;
}

math::Vec3 Camera::forward() const
{
    const float c = std::cos(pitch);
    return {-std::sin(yaw) * c, -std::sin(pitch), -std::cos(yaw) * c};
}

void Camera::turn(float dx, float dy, bool fixed_eye)
{
    const auto eye = target - forward() * distance;
    const float rate = fixed_eye ? 0.004f : 0.008f;
    yaw -= dx * rate;
    pitch = std::clamp(pitch + dy * rate, -1.5f, 1.5f);
    if (fixed_eye)
        target = eye + forward() * distance;
}

void Camera::move(float forward_steps, float strafe, float up, bool fast, float seconds)
{
    const math::Vec3 right{std::cos(yaw), 0, -std::sin(yaw)};
    const auto delta = forward() * forward_steps + right * strafe + math::Vec3{0, up, 0};
    if (const auto direction = math::normalized(delta)) {
        const float speed = std::clamp(distance * 0.6f, 0.4f, 30.f) * (fast ? 3.f : 1.f);
        target = target + *direction * (speed * std::clamp(seconds, 0.f, 0.05f));
    }
}

} // namespace editor
