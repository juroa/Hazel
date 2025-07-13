#pragma once

#include <archetra/math/math.hpp>
#include <archetra/render_vk/render.hpp>

#include <array>

namespace demo {

namespace math = archetra::math;
namespace vk = archetra::render_vk;

// GL clip (x, y, z, w) to Vulkan (x, -y, (z+w)/2, w), column by column.
inline constexpr math::Mat4 vulkan_from_gl{{
    1,  0, 0,    0,
    0, -1, 0,    0,
    0,  0, 0.5f, 0,
    0,  0, 0.5f, 1,
}};

inline std::array<vk::Vertex, 36> cube_vertices()
{
    // Front corners 0..3, then matching back corners 4..7.
    constexpr math::Vec3 corners[] = {
        {-0.5f, -0.5f,  0.5f}, {0.5f, -0.5f,  0.5f},
        { 0.5f,  0.5f,  0.5f}, {-0.5f, 0.5f,  0.5f},
        {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f},
        { 0.5f,  0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
    };
    std::array<vk::Vertex, 36> vertices;
    auto next = vertices.begin();
    const auto face = [&](int a, int b, int c, int d, math::Vec3 color) {
        for (int index : {a, b, c, a, c, d}) {
            const auto [x, y, z] = corners[index];
            *next++ = {x, y, z, color.x, color.y, color.z};
        }
    };
    face(0, 1, 2, 3, {0.12f, 0.82f, 0.84f}); // Front
    face(5, 4, 7, 6, {0.98f, 0.36f, 0.32f}); // Back
    face(4, 0, 3, 7, {0.24f, 0.37f, 0.91f}); // Left
    face(1, 5, 6, 2, {0.60f, 0.40f, 0.98f}); // Right
    face(3, 2, 6, 7, {0.66f, 0.98f, 0.88f}); // Top
    face(4, 5, 1, 0, {1.00f, 0.73f, 0.24f}); // Bottom
    return vertices;
}

} // namespace demo
