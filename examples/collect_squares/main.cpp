#include "game.hpp"

#include <archetra/math/math.hpp>
#include <archetra/platform_glfw/window.hpp>
#include <archetra/render_gl/render.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace squares = collect_squares;
namespace math = archetra::math;
namespace platform = archetra::platform;
namespace gl = archetra::render_gl;

namespace {

constexpr auto vertex_shader = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec3 color;
uniform mat4 clipFromLocal;
out vec3 vertexColor;

void main()
{
    gl_Position = clipFromLocal * vec4(position, 0.0, 1.0);
    vertexColor = color;
}
)";

constexpr auto fragment_shader = R"(#version 330 core
in vec3 vertexColor;
out vec4 pixel;
void main() { pixel = vec4(vertexColor, 1.0); }
)";

using Vertices = std::vector<gl::Vertex>;

void rectangle(Vertices& vertices, float x, float y, float w, float h, math::Vec3 color)
{
    const auto [r, g, b] = color;
    const gl::Vertex a{x - w / 2, y - h / 2, r, g, b};
    const gl::Vertex btm{x + w / 2, y - h / 2, r, g, b};
    const gl::Vertex c{x + w / 2, y + h / 2, r, g, b};
    const gl::Vertex d{x - w / 2, y + h / 2, r, g, b};
    vertices.insert(vertices.end(), {a, btm, c, a, c, d});
}

gl::Mesh make_board()
{
    Vertices board;
    rectangle(board, 0, 0, squares::width + 4, squares::height + 4, {0.22f, 0.35f, 0.49f});
    rectangle(board, 0, 0, squares::width, squares::height, {0.065f, 0.10f, 0.18f});
    for (float y = -176; y <= 176; y += 32)
        for (float x = -288; x <= 288; x += 32)
            rectangle(board, x, y, 2, 2, {0.18f, 0.26f, 0.39f});
    return gl::Mesh::from_vertices(board);
}

gl::Mesh make_player()
{
    Vertices player;
    rectangle(player, 0, 0, 1, 1, {0.07f, 0.68f, 0.67f});
    rectangle(player, 0, 0.055f, 1, 0.89f, {0.31f, 1, 0.83f});
    for (float x : {-0.18f, 0.18f})
        rectangle(player, x, 0.06f, 0.11f, 0.23f, {0.04f, 0.12f, 0.20f});
    return gl::Mesh::from_vertices(player);
}

gl::Mesh make_target()
{
    Vertices target;
    rectangle(target, 0, 0, 1, 1, {1, 0.57f, 0.17f});
    rectangle(target, 0, 0.07f, 1, 0.86f, {1, 0.82f, 0.29f});
    rectangle(target, 0, 0.07f, 0.44f, 0.44f, {1, 0.96f, 0.69f});
    return gl::Mesh::from_vertices(target);
}

void update(squares::Simulation& simulation, platform::Window& window, double elapsed)
{
    using platform::Key;
    squares::Input held, pressed;
    const auto sample = [&](Key letter, Key arrow, bool& down, bool& tap) {
        down = window.key_down(letter) || window.key_down(arrow);
        // Drain both aliases even if the first one was pressed.
        const bool letter_press = window.take_key_press(letter);
        tap = window.take_key_press(arrow) || letter_press;
    };
    sample(Key::a, Key::left, held.left, pressed.left);
    sample(Key::d, Key::right, held.right, pressed.right);
    sample(Key::w, Key::up, held.up, pressed.up);
    sample(Key::s, Key::down, held.down, pressed.down);
    pressed.restart = window.take_key_press(Key::r);
    simulation.advance(elapsed, held, pressed);
}

std::string title(const squares::Game& game)
{
    return "Collect Squares  |  " + std::to_string(game.score()) + " / " +
           std::to_string(squares::targets.size()) +
           (game.complete() ? "  |  Complete!" : "  |  Move with WASD or arrows") +
           "  |  R to restart";
}

} // namespace

int main()
{
    try {
        squares::Simulation simulation;
        const auto& game = simulation.game;
        platform::Session session;
        platform::Window window(session, 1008, 648, title(game).c_str());
        window.make_current();
        gl::initialize(platform::get_gl_proc_address);
        const auto program = gl::Program::from_glsl(vertex_shader, fragment_shader);
        const auto board = make_board();
        const auto player = make_player();
        const auto target = make_target();

        using Clock = std::chrono::steady_clock;
        auto previous = Clock::now();
        while (!window.should_close()) {
            session.poll_events();
            if (window.should_close())
                break;

            const auto [width, height] = window.framebuffer_size();
            if (!gl::begin_frame(width, height, {0.025f, 0.04f, 0.09f, 1})) {
                session.wait_events();
                previous = Clock::now(); // Exclude the suspended interval.
                continue;
            }

            const auto now = Clock::now();
            const auto old_score = game.score();
            update(simulation, window, std::chrono::duration<double>(now - previous).count());
            previous = now;
            if (game.score() != old_score)
                window.set_title(title(game).c_str());

            // Fit the board plus a 16-unit margin with one common pixel scale.
            const float scale = std::min(float(width) / (squares::width + 32),
                                         float(height) / (squares::height + 32));
            const auto clip = math::scaling({2 * scale / float(width), 2 * scale / float(height), 1});
            const auto draw = [&](const gl::Mesh& mesh, squares::Point center, float side) {
                const auto model = math::translation({center.x, center.y, 0}) *
                                   math::scaling({side, side, 1});
                program.set_mat4("clipFromLocal", (clip * model).elements);
                gl::draw(program, mesh);
            };
            draw(board, {}, 1);
            for (std::size_t i = 0; i < squares::targets.size(); ++i) {
                if (!game.collected[i])
                    draw(target, squares::targets[i], squares::target_side);
            }
            draw(player, game.player, squares::player_side);
            window.swap_buffers();
        }
    } catch (const std::exception& error) {
        std::cerr << "collect_squares: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
