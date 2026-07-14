#include "viewport.hpp"

#include <archetra/platform_glfw/window.hpp>
#include <GLFW/glfw3.h>

#include <array>
#include <stdexcept>

namespace editor {
namespace gl = archetra::render_gl;
namespace {

// The horizontal plane carries the grid. A second plane faces the eye around Y.
gl::Mesh guide_planes()
{
    std::array<gl::Vertex3D, 12> vertices{};
    auto next = vertices.begin();
    for (float vertical : {0.f, 1.f})
        for (int corner : {0, 1, 3, 0, 3, 2})
            *next++ = {corner & 1 ? 200.f : -200.f, corner & 2 ? 200.f : -200.f, vertical, 0, 0, 0};
    return gl::Mesh::from_vertices_3d(vertices);
}

constexpr auto guide_vertex = R"(#version 330 core
layout(location = 0) in vec3 point;
uniform mat4 clipFromWorld;
out vec2 uv;
flat out int vertical;
void main()
{
    uv = point.xy;
    vertical = int(point.z);
    vec3 right = normalize(vec3(clipFromWorld[0].x, 0, clipFromWorld[2].x));
    vec3 position = vertical == 0 ? vec3(uv.x, 0, uv.y) : right * uv.x + vec3(0, uv.y, 0);
    gl_Position = clipFromWorld * vec4(position, 1);
})";

constexpr auto guide_fragment = R"(#version 330 core
in vec2 uv;
flat in int vertical;
out vec4 pixel;
void main()
{
    vec2 scale = max(fwidth(uv), vec2(0.00001));
    vec2 axes = 1 - smoothstep(vec2(0.22), vec2(1.45), abs(uv) / scale);
    float fade = 1 - smoothstep(5.0, 32.0, 1.0 / gl_FragCoord.w);
    if (vertical == 1) {
        pixel = vec4(0.075, 0.61, 0.39, axes.x * 0.84 * fade);
        return;
    }
    vec2 distance = abs(fract(uv + 0.5) - 0.5) / scale;
    vec2 lines = (1 - smoothstep(vec2(0), vec2(1.05), distance)) *
                 (1 - smoothstep(vec2(0.045), vec2(0.4), scale));
    float axis = max(axes.x, axes.y);
    vec3 tint = axes.y >= axes.x ? vec3(0.93, 0.28, 0.34) : vec3(0.22, 0.49, 0.94);
    vec3 color = mix(vec3(0.44, 0.59, 0.76), tint, smoothstep(0.0, 0.45, axis));
    pixel = vec4(color, max(max(lines.x, lines.y) * 0.26, axis * 0.82) * fade);
})";

} // namespace

Viewport::Viewport()
    : cube(scene_view::cube()), planes(guide_planes()), normal(scene_view::program()),
      selected(gl::Program::from_glsl(scene_view::vertex, R"(#version 330 core
in float shade;
out vec4 pixel;
void main() { pixel = vec4(vec3(1, 0.68, 0.31) * shade, 1); })")),
      grid(gl::Program::from_glsl(guide_vertex, guide_fragment))
{
}

void Viewport::begin(Pixels area, bool dark) const
{
    const gl::ClearColor light{233.f / 255, 241.f / 255, 252.f / 255, 1};
    const gl::ClearColor night{57.f / 255, 61.f / 255, 67.f / 255, 1};
    (void)gl::begin_frame(area.width, area.height, dark ? night : light, gl::DepthTest::less);
    glViewport(area.x, area.y, area.width, area.height);
}

void Viewport::draw(const archetra::math::Mat4& matrix, bool highlight) const
{
    const auto& program = highlight ? selected : normal;
    program.set_mat4("clipFromLocal", matrix.elements);
    gl::draw(program, cube);
}

void Viewport::guides(const archetra::math::Mat4& clip) const
{
    grid.set_mat4("clipFromWorld", clip.elements);
    // GL 1.1 headers omit separate RGB and alpha factors. Preserve both pairs.
    using Blend = void (APIENTRY *)(GLenum, GLenum, GLenum, GLenum);
    const auto blend = reinterpret_cast<Blend>(archetra::platform::get_gl_proc_address("glBlendFuncSeparate"));
    if (!blend)
        throw std::runtime_error("Missing glBlendFuncSeparate");
    constexpr GLenum src_rgb = 0x80C9, dst_rgb = 0x80C8, src_alpha = 0x80CB, dst_alpha = 0x80CA;
    GLint sr, dr, sa, da;
    glGetIntegerv(src_rgb, &sr);
    glGetIntegerv(dst_rgb, &dr);
    glGetIntegerv(src_alpha, &sa);
    glGetIntegerv(dst_alpha, &da);
    // begin_frame established depth writes and disabled blending. Keep depth testing.
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    blend(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    gl::draw(grid, planes);
    blend(sr, dr, sa, da);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

void Viewport::finish(int width, int height) const
{
    glViewport(0, 0, width, height);
}

} // namespace editor
