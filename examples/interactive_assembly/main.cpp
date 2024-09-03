#include "../opengl/cube.hpp"
#include "assembly.hpp"
#include "hierarchy.hpp"

#include <archetra/math/math.hpp>
#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_gl/render.hpp>

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <iostream>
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
    vertexColor = color * (1.0 - 0.36 * distanceFade);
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
        platform::Window window(session, 960, 640,
            "Archetra | A/D base   W/S shoulder   Up/Down elbow   Left attach/detach   Right turn   R reset");
        window.make_current();
        gl::initialize(platform::get_gl_proc_address);

        const auto program = gl::Program::from_glsl(vertex_shader, fragment_shader);
        const auto mesh = gl::Mesh::from_vertices_3d(demo::gl_cube_vertices());
        const auto view = math::look_at({-0.8f, 3.7f, 8.1f}, {-0.35f, 1.35f, 0.25f}, {0, 1, 0});
        if (!view)
            throw std::runtime_error("Invalid camera basis");

        assembly::Assembly arm;
        using Clock = std::chrono::steady_clock;
        auto last = Clock::now();
        while (!window.should_close()) {
            session.poll_events();
            if (window.should_close())
                break;

            const auto [width, height] = window.framebuffer_size();
            if (!gl::begin_frame(width, height, {0.035f, 0.055f, 0.11f, 1}, gl::DepthTest::less)) {
                session.wait_events();
                last = Clock::now();
                continue;
            }

            using platform::Key;
            const assembly::Held held{
                window.key_down(Key::a), window.key_down(Key::d),
                window.key_down(Key::w), window.key_down(Key::s),
                window.key_down(Key::up), window.key_down(Key::down)};
            const assembly::Presses presses{
                window.take_key_press(Key::r), window.take_key_press(Key::left),
                window.take_key_press(Key::right)};
            const auto now = Clock::now();
            arm.advance(std::chrono::duration<double>(now - last).count(), held, presses);
            last = now;

            const auto snapshot = hierarchy::world_transforms(arm.world);
            const auto projection = math::perspective(0.83f, float(width) / float(height), 0.15f, 50);
            if (!projection)
                throw std::runtime_error("Invalid perspective projection");
            const auto clip_from_world = *projection * *view;
            for (std::size_t i = 0; i < snapshot.entities.size(); ++i) {
                if (!arm.world.has<assembly::Renderable>(snapshot.entities[i]))
                    continue;
                const auto clip_from_local = clip_from_world * snapshot.transforms[i];
                program.set_mat4("clipFromLocal", clip_from_local.elements);
                gl::draw(program, mesh);
            }
            window.swap_buffers();
        }
    } catch (const std::exception& error) {
        std::cerr << "interactive_assembly: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
