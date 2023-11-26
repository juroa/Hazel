#pragma once

#include <array>
#include <cstddef>
#include <optional>

namespace archetra::math {

struct Vec3 {
    float x, y, z;
};

struct Vec4 {
    float x, y, z, w;
};

constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator*(Vec3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

constexpr Vec3 cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float length(Vec3 v);
// No direction exists for a zero or non-finite vector.
[[nodiscard]] std::optional<Vec3> normalized(Vec3 v);

// Column vectors, column-major storage. Indices are (row, column) in [0, 3].
// Mat4{} is zero. For affine transforms use w = 1 for points, 0 for directions.
struct Mat4 {
    std::array<float, 16> elements{};

    constexpr float& operator()(std::size_t row, std::size_t column)
    {
        return elements[4 * column + row];
    }
    constexpr float operator()(std::size_t row, std::size_t column) const
    {
        return elements[4 * column + row];
    }
};

// A * B applies B first. Right-handed world, +Y up, camera looks along -Z.
Mat4 operator*(const Mat4& a, const Mat4& b);
Vec4 operator*(const Mat4& m, Vec4 v);
Mat4 translation(Vec3 offset);
Mat4 scaling(Vec3 factors);
Mat4 rotation_x(float radians);
Mat4 rotation_y(float radians);

// World to view. Rejects a missing direction or an unstable up/forward basis.
[[nodiscard]] std::optional<Mat4> look_at(Vec3 eye, Vec3 target, Vec3 up);
// View to clip. Positive distances, 0 < near < far, aspect = width / height.
// After division by w, the near and far planes map to -1 and +1.
[[nodiscard]] std::optional<Mat4> perspective(float vertical_fov_radians, float aspect,
                                              float near_plane, float far_plane);

} // namespace archetra::math
