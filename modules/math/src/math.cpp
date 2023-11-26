#include <archetra/math/math.hpp>

#include <cmath>
#include <limits>
#include <numbers>

namespace archetra::math {

float length(Vec3 v)
{
    return std::hypot(v.x, v.y, v.z);
}

std::optional<Vec3> normalized(Vec3 v)
{
    // The norm can exceed float range even though the direction fits.
    const double norm = std::hypot(double(v.x), double(v.y), double(v.z));
    if (norm == 0 || !std::isfinite(norm))
        return std::nullopt;
    return Vec3{float(v.x / norm), float(v.y / norm), float(v.z / norm)};
}

Mat4 operator*(const Mat4& a, const Mat4& b)
{
    Mat4 result;
    for (std::size_t column = 0; column < 4; ++column)
        for (std::size_t row = 0; row < 4; ++row)
            for (std::size_t k = 0; k < 4; ++k)
                result(row, column) += a(row, k) * b(k, column);
    return result;
}

Vec4 operator*(const Mat4& m, Vec4 v)
{
    const auto row_dot = [&](std::size_t row) {
        return m(row, 0) * v.x + m(row, 1) * v.y + m(row, 2) * v.z + m(row, 3) * v.w;
    };
    return {row_dot(0), row_dot(1), row_dot(2), row_dot(3)};
}

Mat4 scaling(Vec3 factors)
{
    Mat4 m;
    m(0, 0) = factors.x;
    m(1, 1) = factors.y;
    m(2, 2) = factors.z;
    m(3, 3) = 1;
    return m;
}

Mat4 translation(Vec3 offset)
{
    Mat4 m = scaling({1, 1, 1});
    m(0, 3) = offset.x;
    m(1, 3) = offset.y;
    m(2, 3) = offset.z;
    return m;
}

Mat4 rotation_x(float radians)
{
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 m = scaling({1, c, c});
    m(1, 2) = -s;
    m(2, 1) = s;
    return m;
}

Mat4 rotation_y(float radians)
{
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 m = scaling({c, 1, c});
    m(0, 2) = s;
    m(2, 0) = -s;
    return m;
}

std::optional<Mat4> look_at(Vec3 eye, Vec3 target, Vec3 up)
{
    const auto forward = normalized(target - eye);
    const auto up_direction = normalized(up);
    if (!forward || !up_direction)
        return std::nullopt;

    // For unit inputs this length is |sin(angle)|. Reject cancellation
    // within a few float rounding errors before amplifying it to unit length.
    const Vec3 side = cross(*forward, *up_direction);
    const float sine = length(side);
    if (sine <= 8 * std::numeric_limits<float>::epsilon())
        return std::nullopt;

    const Vec3 right = side * (1 / sine);
    const Vec3 back = *forward * -1;
    const Vec3 axes[] = {right, cross(back, right), back};
    Mat4 view;
    for (std::size_t row = 0; row < 3; ++row) {
        const Vec3 axis = axes[row];
        view(row, 0) = axis.x;
        view(row, 1) = axis.y;
        view(row, 2) = axis.z;
        view(row, 3) = -dot(axis, eye);
        if (!std::isfinite(view(row, 3)))
            return std::nullopt;
    }
    view(3, 3) = 1;
    return view;
}

std::optional<Mat4> perspective(float vertical_fov_radians, float aspect,
                                float near_plane, float far_plane)
{
    if (!(vertical_fov_radians > 0 && vertical_fov_radians < std::numbers::pi_v<float> &&
          aspect > 0 && std::isfinite(aspect) &&
          near_plane > 0 && far_plane > near_plane && std::isfinite(far_plane)))
        return std::nullopt;

    // Form the products in double so a large near * far does not overflow
    // while the final depth coefficient is still representable.
    const double n = near_plane;
    const double f = far_plane;
    const double y = 1 / std::tan(0.5 * vertical_fov_radians);
    const double x = y / aspect;
    const double depth = 2 * n * f / (f - n);
    constexpr double largest = std::numeric_limits<float>::max();
    if (x > largest || y > largest || depth > largest || float(x) == 0)
        return std::nullopt;

    Mat4 m;
    m(0, 0) = float(x);
    m(1, 1) = float(y);
    m(2, 2) = float(-(f + n) / (f - n));
    m(2, 3) = float(-depth);
    m(3, 2) = -1;
    return m;
}

} // namespace archetra::math
