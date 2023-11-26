#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_gl/render.hpp>

#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cmath>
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

void check_transforms_and_depth(platform::Session& session, platform::Window& window)
{
    constexpr auto transform_vertex = R"(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
uniform mat4 clipFromLocal;
out vec3 tint;
void main()
{
    gl_Position = clipFromLocal * vec4(position, 1);
    tint = gl_Position.z < 0 ? color : color.grb;
}
)";
    constexpr gl::Vertex3D triangle[] = {
        {-0.5f, -0.75f, 0.25f, 1, 0, 0},
        { 0.5f, -0.75f, 0.25f, 1, 0, 0},
        { 0.0f,  0.75f, 0.25f, 1, 0, 0},
    };
    // Column-major translations overlapping at center with NDC z = -0.25 and +0.5.
    static constexpr float left[]  = {1,0,0,0, 0,1,0,0, 0,0,1,0, -0.25f,0,-0.5f,1};
    static constexpr float right[] = {1,0,0,0, 0,1,0,0, 0,0,1,0,  0.25f,0,0.25f,1};
    const auto program = gl::Program::from_glsl(transform_vertex, fragment);
    const auto mesh = gl::Mesh::from_vertices_3d(triangle);
    expect_error("Missing active uniform", [&] { program.set_mat4("missing", left); });
    const auto draw_at = [&](std::span<const float, 16> matrix) {
        glUseProgram(0);
        program.set_mat4("clipFromLocal", matrix);
        gl::draw(program, mesh);
    };

    for (bool near_first : {true, false}) {
        if (!near_first) {
            glfwSetWindowSize(glfwGetCurrentContext(), 280, 160);
            session.poll_events();
        }
        const auto [width, height] = window.framebuffer_size();
        glDepthMask(GL_TRUE);
        glClearDepth(0);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_GREATER);
        glDepthRange(1, 0);
        if (!gl::begin_frame(width, height, {}, gl::DepthTest::less))
            throw std::runtime_error("No drawable depth frame");
        GLint viewport[4]{};
        glGetIntegerv(GL_VIEWPORT, viewport);
        if (viewport[2] != width || viewport[3] != height)
            throw std::runtime_error("Viewport did not follow framebuffer size");

        if (near_first) {
            draw_at(left);
            draw_at(right);
        } else {
            draw_at(right);
            draw_at(left);
        }
        const auto check_pixel = [&](int x, int red, int green, float depth) {
            GLubyte rgba[4]{};
            float z = 0;
            glReadPixels(x, height / 3, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            glReadPixels(x, height / 3, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &z);
            // Allow one quantization step of a 16-bit depth buffer.
            if (rgba[0] != red || rgba[1] != green || !(std::abs(z - depth) <= 1.0f / 65535) ||
                glGetError() != GL_NO_ERROR)
                throw std::runtime_error("Unexpected transformed color or depth");
        };
        check_pixel(width / 4, 255, 0, 0.375f);
        check_pixel(width / 2, 255, 0, 0.375f);
        check_pixel(3 * width / 4, 0, 255, 0.75f);
        std::cout << width << 'x' << height << (near_first ? " near first" : " far first")
                  << ": transformed color and depth verified\n";
    }
}

void check_key_presses(platform::Session& session, platform::Window& window)
{
    // Exercise the installed callback directly, without relying on OS key timing.
    auto* native = glfwGetCurrentContext();
    const auto callback = glfwSetKeyCallback(native, nullptr);
    if (!callback)
        throw std::runtime_error("Missing window key callback");
    glfwSetKeyCallback(native, callback);

    using platform::Key;
    for (const auto& [code, key] : {std::pair{GLFW_KEY_UP, Key::up},
                                    std::pair{GLFW_KEY_LEFT, Key::left},
                                    std::pair{GLFW_KEY_DOWN, Key::down},
                                    std::pair{GLFW_KEY_RIGHT, Key::right}}) {
        callback(native, code, 0, GLFW_PRESS, 0);
        callback(native, code, 0, GLFW_RELEASE, 0);
        if (!window.take_key_press(key) || window.take_key_press(key))
            throw std::runtime_error("Arrow press missing or repeated");
    }
    for (int i = 0; i < 2; ++i) {
        callback(native, GLFW_KEY_R, 0, GLFW_PRESS, 0);
        callback(native, GLFW_KEY_R, 0, GLFW_RELEASE, 0);
    }
    session.poll_events();
    session.poll_events();
    if (!window.take_key_press(Key::r) || window.take_key_press(Key::r))
        throw std::runtime_error("Press did not persist or coalesce");
    callback(native, GLFW_KEY_R, 0, GLFW_REPEAT, 0);
    if (window.take_key_press(Key::r))
        throw std::runtime_error("Repeat produced a new press");
}

int main()
{
    try {
        platform::Session session;
        expect_error("Session", [] { platform::Session duplicate; });
        if (platform::get_gl_proc_address("glClear"))
            throw std::runtime_error("Unexpected procedure lookup without a current context");

        platform::Window window(session, 160, 120, "Archetra graphics checks");
        window.make_current();
        check_key_presses(session, window);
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

        check_transforms_and_depth(session, window);
        const auto [width, height] = window.framebuffer_size();
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, 0, 0);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        if (!gl::begin_frame(width, height, {0, 0, 1, 1}))
            throw std::runtime_error("No drawable framebuffer");
        if (glIsEnabled(GL_DEPTH_TEST))
            throw std::runtime_error("Depth test leaked into the default frame");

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
