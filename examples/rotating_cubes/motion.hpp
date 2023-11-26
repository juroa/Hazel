#pragma once

#include <archetra/math/math.hpp>

#include <cmath>
#include <numbers>

namespace rotating_cubes {
namespace math = archetra::math;

struct Cube {
    math::Vec3 center;
    float side;
    float tilt;
    float initial_yaw;
    double radians_per_second;

    math::Mat4 model(double seconds) const
    {
        const double turn = std::remainder(seconds * radians_per_second, 2 * std::numbers::pi);
        const auto rotation = math::rotation_y(initial_yaw + float(turn)) * math::rotation_x(tilt);
        return math::translation(center) * rotation * math::scaling({side, side, side});
    }
};

inline constexpr Cube cubes[] = {
    {{ 0.00f,  0.00f,  0.65f}, 1.90f,  0.48f,  0.65f,  0.58},
    {{-2.35f,  0.45f, -0.80f}, 1.56f, -0.46f,  2.50f, -0.85},
    {{ 2.35f, -0.45f, -0.80f}, 1.48f,  0.68f, -0.95f,  1.08},
};

} // namespace rotating_cubes
