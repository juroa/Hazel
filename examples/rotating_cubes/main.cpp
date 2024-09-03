#include "motion.hpp"
#include "../opengl/cube.hpp"
#include <archetra/math/math.hpp>
#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_gl/render.hpp>

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace math = archetra::math;
namespace platform = archetra::platform;
namespace gl = archetra::render_gl;

constexpr auto vertex_shader = R"(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
uniform mat4 clipFromLocal;
out vec3 vertexColor;

void main()
{
    gl_Position = clipFromLocal * vec4(position, 1.0);
    // Here clip w is the distance along the camera's forward axis.
    // Separate overlapping faces of the same color over this scene's depth range.
    float distanceFade = smoothstep(4.0, 9.0, gl_Position.w);
    vertexColor = color * (1.0 - 0.48 * distanceFade);
}
)";

constexpr auto fragment_shader = R"(#version 330 core
in vec3 vertexColor;
out vec4 pixel;

void main()
{
    pixel = vec4(vertexColor, 1.0);
}
)";

int main()
{
    try {
        platform::Session session;
        platform::Window window(session, 1024, 680, "Archetra | Rotating Cubes");
        window.make_current();
        gl::initialize(platform::get_gl_proc_address);

        const auto program = gl::Program::from_glsl(vertex_shader, fragment_shader);
        const auto mesh = gl::Mesh::from_vertices_3d(demo::gl_cube_vertices());
        const auto view = math::look_at({0, 0.45f, 6.2f}, {0, 0, 0}, {0, 1, 0});
        if (!view)
            throw std::runtime_error("Invalid camera basis");

        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        while (!window.should_close()) {
            session.poll_events();
            if (window.should_close())
                break;

            const auto [width, height] = window.framebuffer_size();
            if (!gl::begin_frame(width, height, {0.035f, 0.055f, 0.11f, 1}, gl::DepthTest::less)) {
                session.wait_events();
                continue;
            }

            const float aspect = float(width) / float(height);
            const auto projection = math::perspective(std::numbers::pi_v<float> / 4, aspect, 0.1f, 50);
            if (!projection)
                throw std::runtime_error("Invalid perspective projection");

            const auto clip_from_world = *projection * *view;
            const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
            for (const auto& cube : rotating_cubes::cubes) {
                const auto clip_from_local = clip_from_world * cube.model(seconds);
                program.set_mat4("clipFromLocal", clip_from_local.elements);
                gl::draw(program, mesh);
            }
            window.swap_buffers();
        }
    } catch (const std::exception& error) {
        std::cerr << "rotating_cubes: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
