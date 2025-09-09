#pragma once

#include <archetra/render_gl/render.hpp>

#include <array>

namespace scene_view {
namespace gl = archetra::render_gl;

inline gl::Mesh cube()
{
    std::array<gl::Vertex3D, 36> vertices;
    auto next = vertices.begin();
    for (int axis = 0; axis < 3; ++axis) {
        for (float sign : {-1.f, 1.f}) {
            const float shade = (axis == 0 ? 0.64f : axis == 1 ? 1.f : 0.82f) * (sign < 0 ? 0.84f : 1);
            for (int corner : {0, 1, 3, 0, 3, 2}) {
                float point[3];
                point[axis] = sign * 0.5f;
                point[(axis + 1) % 3] = (corner & 1) ? 0.5f : -0.5f;
                point[(axis + 2) % 3] = (corner & 2) ? 0.5f : -0.5f;
                *next++ = {point[0], point[1], point[2], shade, shade, shade};
            }
        }
    }
    return gl::Mesh::from_vertices_3d(vertices);
}

inline constexpr auto vertex = R"(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
uniform mat4 clipFromLocal;
out float shade;
void main() {
    gl_Position = clipFromLocal * vec4(position, 1);
    shade = color.r;
})";

inline gl::Program program()
{
    return gl::Program::from_glsl(vertex, R"(#version 330 core
in float shade;
out vec4 pixel;
void main() { pixel = vec4(vec3(0.36, 0.91, 0.82) * shade, 1); })");
}

} // namespace scene_view
