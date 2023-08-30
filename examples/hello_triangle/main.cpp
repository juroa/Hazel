#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_gl/render.hpp>

#include <cstdlib>
#include <exception>
#include <iostream>

namespace platform = archetra::platform;
namespace gl = archetra::render_gl;

constexpr gl::Vertex vertices[] = {
    {-0.68f, -0.59f, 1.00f, 0.29f, 0.21f},
    { 0.68f, -0.59f, 0.10f, 0.85f, 0.98f},
    { 0.00f,  0.74f, 1.00f, 0.87f, 0.30f},
};

constexpr auto vertex_shader = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec3 color;
out vec3 vertexColor;

void main()
{
    gl_Position = vec4(position, 0.0, 1.0);
    vertexColor = color;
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
        platform::Window window(session, 800, 600, "Archetra | Hello Triangle");
        window.make_current();
        gl::initialize(platform::get_gl_proc_address);

        const auto program = gl::Program::from_glsl(vertex_shader, fragment_shader);
        const auto mesh = gl::Mesh::from_vertices(vertices);

        while (!window.should_close()) {
            session.poll_events();
            if (window.should_close())
                break;

            const auto [width, height] = window.framebuffer_size();
            if (!gl::begin_frame(width, height, {0.035f, 0.055f, 0.10f, 1.0f})) {
                session.wait_events();
                continue;
            }
            gl::draw(program, mesh);
            window.swap_buffers();
        }
        // Reverse destruction order keeps the context current for mesh and program.
    } catch (const std::exception& error) {
        std::cerr << "hello_triangle: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
