#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_gl/render.hpp>

#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace platform = archetra::platform;
namespace gl = archetra::render_gl;

constexpr auto vertex = R"(#version 330 core
layout(location = 0) in vec2 position;
out vec3 tint;
void main() { tint = vec3(1, 0, 0); gl_Position = vec4(position, 0, 1); }
)";
constexpr auto fragment = R"(#version 330 core
in vec3 tint;
out vec4 color;
void main() { color = vec4(tint, 1); }
)";
constexpr auto conflicting_vertex = R"(#version 330 core
uniform vec4 value;
void main() { gl_Position = value; }
)";
constexpr auto conflicting_fragment = R"(#version 330 core
uniform float value;
out vec4 color;
void main() { color = vec4(value); }
)";
constexpr gl::Vertex vertices[] = {{-1, -1, 0, 0, 0}, {1, -1, 0, 0, 0}, {0, 1, 0, 0, 0}};

void expect_error(std::string_view text, auto operation)
{
    try {
        operation();
    } catch (const std::exception& error) {
        if (std::string_view(error.what()).find(text) == std::string_view::npos)
            throw;
        std::cout << "Expected: " << error.what() << '\n';
        return;
    }
    throw std::runtime_error("Missing diagnostic: " + std::string(text));
}

struct Bindings {
    GLint program, vao, buffer;

    Bindings()
    {
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
        if (!program || !vao || !buffer)
            throw std::runtime_error("Expected live objects");
    }

    void check_released() const
    {
        // Do not unbind here. A program still current would remain alive.
        if (glIsProgram(program) || glIsVertexArray(vao) || glIsBuffer(buffer) ||
            glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Resource cleanup failed");
    }
};

int main()
{
    try {
        platform::Session session;
        expect_error("Session", [] { platform::Session duplicate; });
        if (platform::get_gl_proc_address("glClear"))
            throw std::runtime_error("Unexpected procedure lookup without a current context");

        platform::Window window(session, 160, 120, "Archetra graphics checks");
        window.make_current();
        if (platform::get_gl_proc_address(nullptr) || !platform::get_gl_proc_address("glClear"))
            throw std::runtime_error("Procedure lookup failed on active context");
        session.poll_events();
        glfwPostEmptyEvent();
        session.wait_events();

        expect_error("not initialized", [] { (void)gl::begin_frame(1, 1, {}); });
        expect_error("not initialized", [] { gl::Mesh::from_vertices(vertices); });
        expect_error("not initialized", [] { gl::Program::from_glsl(vertex, fragment); });
        if (gl::begin_frame(0, 1, {}))
            throw std::runtime_error("Zero extent accepted before initialization");

        gl::initialize(platform::get_gl_proc_address);
        std::cout << glGetString(GL_VERSION) << " / " << glGetString(GL_RENDERER) << '\n';

        expect_error("Fragment shader: invalid source length", [] {
            gl::Program::from_glsl("invalid", {});
        });
        expect_error("Vertex shader compilation", [] { gl::Program::from_glsl("invalid", fragment); });
        expect_error("Program link failed", [] {
            gl::Program::from_glsl(conflicting_vertex, conflicting_fragment);
        });
        expect_error("complete triangles", [] { gl::Mesh::from_vertices({}); });

        const auto [width, height] = window.framebuffer_size();
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, 0, 0);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        if (!gl::begin_frame(width, height, {0, 0, 1, 1}))
            throw std::runtime_error("No drawable framebuffer");

        const auto released = [] {
            auto program = gl::Program::from_glsl(vertex, fragment);
            auto mesh = gl::Mesh::from_vertices(vertices);
            gl::draw(program, mesh);
            const Bindings old;
            auto replacement = gl::Program::from_glsl(vertex, fragment);
            auto geometry = gl::Mesh::from_vertices(vertices);
            program = std::move(replacement);
            mesh = std::move(geometry);
            old.check_released();

            auto moved_program = std::move(program);
            auto moved_mesh = std::move(mesh);
            glBindVertexArray(0);
            glClear(GL_COLOR_BUFFER_BIT);
            gl::draw(moved_program, moved_mesh);
            return Bindings{};
        }();
        released.check_released();

        GLubyte center[4]{}, corner[4]{};
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, center);
        glReadPixels(0, height - 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, corner);
        if (center[0] != 255 || center[2] != 0 || corner[0] != 0 || corner[2] != 255 ||
            glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Expected a red center and blue corner");

        auto program = gl::Program::from_glsl(vertex, fragment);
        auto mesh = gl::Mesh::from_vertices(vertices);
        gl::draw(program, mesh);
        const Bindings before_failure;
        expect_error("Fragment shader compilation", [&] {
            auto owned_program = std::move(program);
            auto owned_mesh = std::move(mesh);
            gl::Program::from_glsl(vertex, "invalid");
        });
        before_failure.check_released();
        window.swap_buffers();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
