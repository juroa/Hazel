#pragma once

#include <archetra/math/math.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace scene_view {
namespace math = archetra::math;

struct Camera {
    math::Vec3 target{};
    float yaw = 0.64f, pitch = 0.4f, distance = 5;

    std::optional<math::Mat4> clip(float aspect) const
    {
        const float radius = distance * std::cos(pitch);
        const auto eye = target + math::Vec3{radius * std::sin(yaw), distance * std::sin(pitch),
                                             radius * std::cos(yaw)};
        const auto view = math::look_at(eye, target, {0, 1, 0});
        const auto projection = math::perspective(0.83f, aspect, 0.025f, 2000);
        if (!view || !projection)
            return std::nullopt;
        return *projection * *view;
    }
};

inline bool finite(const math::Mat4& matrix)
{
    return std::ranges::all_of(matrix.elements, [](float x) { return std::isfinite(x); });
}

} // namespace scene_view
